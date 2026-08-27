# TWS-A2DP-Modem: Repurposing Cheap Earbuds as Wireless Acoustic/Electrical Front-Ends

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32%20(Reference)-orange.svg)](firmware/)
[![Platform: Arduino Uno](https://img.shields.io/badge/Platform-Arduino%20Uno%20(Verified)-blue.svg)](receivers/arduino-uno/)
[![Python: 3.8+](https://img.shields.io/badge/Python-3.8%2B-brightgreen.svg)](pc/)

> **The project uses a TWS earbud as a Bluetooth A2DP front-end so that a low-cost MCU without native Bluetooth can receive wireless data through its analog audio output.**

---

## 1. Major Milestone: Non-Bluetooth Arduino Uno Validation

**The concept has been experimentally validated on a completely non-Bluetooth Arduino Uno (8-bit AVR ATmega328P @ 16 MHz).**

```
Phone / PC Host
       |  Bluetooth A2DP (SBC/AAC Audio Stream)
       v
  TWS Earbud (realme Buds)
       |  Analog SPK1 (Speaker Output)
       v
  MCU ADC (Arduino Uno Pin A0)
       |
       v  3-FSK Demodulator (Goertzel Algorithm @ 700 / 1100 / 1700 Hz)
       |  Symbol Synchronization (180 ms Tone / 140 ms Gap)
       v
  Packet Framing & CRC-8 Verification
       |
       v
  Reconstructed Payload String (HELLO, PING, STATUS?, RELAY=1)
```

The ESP32 was used as the initial engineering/reference platform because it provides convenient ADC access and processing headroom for DSP development. The goal is not to replace the ESP32's own Bluetooth capability, but to investigate whether the TWS can serve as a reusable Bluetooth front-end for non-Bluetooth MCUs.

**The Arduino Uno validation proves the concept is not ESP32-specific.**

---

## 2. Hardware Validation & Bench Setups

The modem has been verified across two distinct physical receiver hardware setups:

| Arduino Uno Receiver Validation (Non-Bluetooth Target) | ESP32 Reference Receiver (Engineering Platform) |
| :---: | :---: |
| <img src="docs/images/arduino_uno_setup.jpg" alt="Arduino Uno receiver validation" width="400" /> | <img src="docs/images/esp32_reference_setup.jpg" alt="ESP32 reference receiver" width="400" /> |
| **Arduino Uno receiver validation**: Repurposed TWS earbud speaker output (SPK1) connected directly to Arduino Uno pin A0 via a 10kΩ pulldown resistor, earbud GND connected to Arduino GND, SPK2 left floating. Demonstrates deterministic 3-FSK packet demodulation on an 8-bit MCU without native wireless hardware. | **ESP32 reference receiver**: Initial development bench setup using an ESP32 Dev Module (GPIO 34) and breadboarded TWS earbud driver used for initial mathematical characterization, sampling sweeps, and baseline protocol formulation. |

---

## 3. Validated Receivers

The project distinguishes between reference development, verified production ports, and future hardware investigations:

1. **ESP32 — Reference Receiver**
   - **Role**: Initial engineering and characterization platform.
   - **Hardware**: 32-bit Xtensa Dual-Core @ 240 MHz, ADC1_CH6 (GPIO 34).
   - **Sampling Rate**: $pprox 5,814	ext{ Hz}$ (paced free-running ADC loop).
   - **Firmware**: PlatformIO C++ implementation in [`firmware/`](firmware/).
   - **Status**: **Verified** (sustained $>95\%$ PER benchmarked).

2. **Arduino Uno — Non-Bluetooth Receiver (Verified)**
   - **Role**: Proof of non-Bluetooth MCU compatibility on legacy 8-bit silicon.
   - **Hardware**: 8-bit Microchip ATmega328P @ 16 MHz, 10-bit ADC (Pin A0).
   - **Sampling Rate**: $pprox 9,614	ext{ Hz}$ (deterministic ADC loop).
   - **Resource Footprint**: ~5,500 bytes Flash (17%), ~586 bytes SRAM (28%), 0 heap allocations.
   - **Packet Results**: **4/4 packets verified (100% success rate, 0 missed packets, 0 CRC errors, 0 false triggers)** for `HELLO`, `PING`, `STATUS?`, and `RELAY=1`.
   - **Firmware**: Clean standalone sketches in [`receivers/arduino-uno/`](receivers/arduino-uno/).
   - **Status**: **Verified** (documented in [docs/arduino_uno_validation.md](docs/arduino_uno_validation.md)).

3. **Next Target: CH32V003**
   - **Role**: Ultra-low-cost sub-$0.15 RISC-V deployment target (32-bit QingKe V2C core @ 48 MHz, 2 KB SRAM, 16 KB Flash).
   - **Status**: **PLANNED / NOT YET VERIFIED**. (The Arduino Uno result establishes feasibility for resource-constrained architectures, but CH32V003 hardware execution has not yet been conducted).

---

## 4. Physical Layer (PHY) Specification

To overcome severe non-linear distortion, codec compression artifacts, and acoustic filtering present in cheap earbud amplifiers, the modem utilizes **Ternary Frequency-Shift Keying (3-FSK)**:

| Symbol | Carrier Frequency | Harmonic Relationship & Rationale |
| :---: | :---: | :--- |
| **0** | **700 Hz** | Base frequency; comfortably above earbud high-pass bass roll-off. |
| **1** | **1100 Hz** | Non-harmonic ($1.57 	imes f_0$); immune to 2nd/3rd harmonics. |
| **2** | **1700 Hz** | Non-harmonic ($2.43 	imes f_0$); Preamble Sync, Carrier, End Marker. |

### Modulation & Timing Parameters
- **Trit Encoding**: Base-3 ternary representation (each 8-bit byte is split into two 4-bit nibbles; each nibble is encoded into 3 trits $
ightarrow$ **6 trits per byte**).
- **Tone Duration**: $180	ext{ ms}$ (active audio burst with 5 ms Hann windowing).
- **Guard Gap**: $140	ext{ ms}$ (silence interval preventing inter-symbol interference and codec ring-down).
- **Symbol Period ($T_{	ext{sym}}$)**: $320	ext{ ms}$ ($pprox 3.125	ext{ baud}$).
- **Effective Bitrate**: $pprox 3.2 - 4.5	ext{ bps}$ net payload throughput including framing.

---

## 5. Data-Link Layer (Packet Framing)

All transmissions use structured framing with hardware CRC validation:

```
+------------------+------------+--------------------+------------+------------+
|  Preamble Sync   | Length (L) |  Payload (L Bytes) |   CRC-8    | End Marker |
+------------------+------------+--------------------+------------+------------+
|     6 trits      |  6 trits   |    6 * L trits     |  6 trits   |   1 trit   |
|  [2,0,1,0,1,2]   |  (1 byte)  | (ASCII / Raw Data) |  (0x07)    |    [2]     |
+------------------+------------+--------------------+------------+------------+
```

1. **Preamble Sync**: Fixed sequence `[2, 0, 1, 0, 1, 2]` locks symbol clock and establishes frame boundaries.
2. **Length Field**: Unsigned 1-byte payload length ($1 \le L \le 32$ bytes).
3. **Payload**: Arbitrary ASCII command strings (`HELLO`, `PING`, `STATUS?`, `RELAY=1`) or binary buffers.
4. **CRC-8 Integrity**: CRC-8-CCITT (polynomial `0x07`, init `0x00`) detects bit or symbol corruption.
5. **End Marker**: Single Symbol 2 burst confirming clean frame termination.

---

## 6. Hardware Wiring & BTL Safety

```
[ TWS Earbud (realme Buds) ]                    [ Target MCU (ESP32 / Uno) ]
       SPK1 (Positive Audio) -----------------> ADC Input (ESP32 Pin 34 / Uno Pin A0)
                                                  |
                                                [10kΩ Resistor]
                                                  |
       GND (Earbud Ground) -------------------> GND (MCU Ground)

       SPK2 (Negative Audio) -----------------> [ MUST BE LEFT FLOATING / UNCONNECTED ]
```

> [!CAUTION]
> **Bridge-Tied Load (BTL) Warning**: Earbud speaker drivers use differential H-bridge amplifiers. **SPK2 is an active output, NOT ground.** Connecting SPK2 to MCU GND will create a short circuit across the low-side output driver. Always connect earbud **GND** to MCU GND and leave SPK2 floating.

*(See full schematic and wiring details in [docs/hardware_schematic.md](docs/hardware_schematic.md)).*

---

## 7. Scope & Defensible Claims

To ensure rigorous engineering integrity, the boundaries of this project are clearly defined:

- **Target Capability**: This system is demonstrated to work on **many low-cost ADC-equipped MCUs with sufficient processing capability** (such as the 8-bit AVR ATmega328P and 32-bit Xtensa ESP32). It does not claim that *every* microcontroller will work out of the box.
- **TWS Hardware Variations**: Earbuds differ in dynamic driver impedance, amplifier frequency response, and firmware AGC behavior. The tested frequencies ($700 - 1700	ext{ Hz}$) fall within the speech band of most consumer drivers, but performance may vary across models.
- **Cost Trade-Off**: This project investigates repurposing ubiquitous, discarded consumer electronics as a hardware reuse experiment; it does not claim a repurposed earbud is cheaper than mass-manufactured dedicated BLE modules for commercial production.
- **Protocol Profile**: Operates strictly as a one-way acoustic/electrical data channel over standard Bluetooth A2DP audio profiles. It does not provide bidirectional communication or Bluetooth Serial Port Profile (SPP) emulation.
- **Empirical Nature**: Validation on the Arduino Uno demonstrates portability beyond the ESP32 reference platform, but does not imply universal reliability across all acoustic or noisy electrical environments.

---

## 8. Repository Structure

```
TWS-A2DP-Modem/
├── firmware/                       # Reference receiver firmware (ESP32)
│   ├── platformio.ini              # PlatformIO build configuration
│   ├── include/
│   │   ├── fsk_config.h            # Frequency constants & Goertzel parameters
│   │   ├── crc8.h                  # CRC-8 CCITT calculation
│   │   └── packet.h                # Frame structures & trit codecs
│   └── src/
│       └── main.cpp                # Reference ESP32 demodulator & dispatcher
├── receivers/                      # Microcontroller receiver implementations
│   └── arduino-uno/                # Verified 8-bit AVR Arduino Uno implementation
│       ├── README.md               # Uno wiring & benchmark summary
│       ├── tone_detector/          # Step 1: Raw 3-tone ADC benchmark sketch
│       ├── symbol_sync/            # Step 2: Symbol timing state machine sketch
│       └── packet_receiver/        # Step 3: Complete packet receiver & CRC sketch
├── pc/                             # PC host utilities & Python tools
│   ├── requirements.txt            # Python dependencies (sounddevice, numpy, pyserial)
│   ├── audio_modem.py              # Core modulation & packet serialization engine
│   ├── modem_tx.py                 # Audio transmitter CLI tool
│   ├── modem_cli.py                # Interactive transmitter shell
│   ├── modem_rx_monitor.py         # Serial monitor & live PER calculator
│   └── verify_suite.py             # Automated DSP simulation & verification suite
├── docs/                           # In-depth technical documentation
│   ├── images/                     # Bench setup photographs
│   │   ├── arduino_uno_setup.jpg   # Photo of Arduino Uno validation setup
│   │   └── esp32_reference_setup.jpg # Photo of ESP32 reference bench setup
│   ├── hardware_schematic.md       # Wiring diagrams & BTL protection notes
│   ├── protocol_spec.md            # Physical & Data-Link specification
│   ├── channel_analysis.md         # SBC/AAC codec & analog channel behavior
│   ├── ggwave_vs_custom_fsk.md     # Comparison with multi-carrier protocols
│   └── arduino_uno_validation.md   # Arduino Uno empirical test report
├── experiments/                    # Research records & simulation scripts
│   └── lab_notebook.md             # Chronological development discoveries
├── results/                        # Benchmark data & logs
│   ├── benchmark_summary.md        # Comprehensive multi-platform benchmarks
│   └── sample_logs.md              # Sample serial console captures
├── CONTRIBUTING.md                 # Contribution guidelines
├── LICENSE                         # MIT License
└── README.md                       # Project overview & documentation
```

---

## 9. Quick Start Guide

All commands are designed to be executed directly from the **repository root** without directory switching.

### Step 1: Install Python Host Dependencies
```bash
pip install -r pc/requirements.txt
```

### Step 2: Run Verification Suite
```bash
python pc/verify_suite.py
```

### Step 3: Flash Your Receiver

**For Arduino Uno (Non-Bluetooth Receiver):**
Open [`receivers/arduino-uno/packet_receiver/packet_receiver.ino`](receivers/arduino-uno/packet_receiver/packet_receiver.ino) in the Arduino IDE or compile and upload via Arduino CLI:
```bash
arduino-cli compile --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
arduino-cli upload -p <COM_PORT> --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
```

**For ESP32 (Reference Engineering Receiver):**
Compile and upload via PlatformIO:
```bash
pio run -d firmware
pio run -d firmware --target upload
```

### Step 4: Transmit Commands Over Bluetooth A2DP
Pair your TWS earbud to your PC/Phone via Bluetooth, find the audio device index, and send commands using the matching receiver profile:
```bash
# List available audio output devices
python pc/modem_tx.py --list-devices

# Transmit to ESP32 Reference Receiver (120ms tone / 20ms gap):
python pc/modem_tx.py "HELLO" -d <DEVICE_INDEX> --profile esp32

# Transmit to Arduino Uno Non-Bluetooth Receiver (180ms tone / 140ms gap):
python pc/modem_tx.py "HELLO" -d <DEVICE_INDEX> --profile uno
```

---

## 10. Platform Comparison Matrix

| Feature | ESP32 Reference Platform | Arduino Uno Receiver | Future Target (CH32V003) |
| :--- | :--- | :--- | :--- |
| **Architecture** | 32-bit Xtensa Dual-Core @ 240 MHz | **8-bit AVR ATmega328P @ 16 MHz** | 32-bit RISC-V @ 48 MHz |
| **Native Wireless** | Wi-Fi / Bluetooth onboard | **None (Non-Bluetooth)** | **None (Non-Bluetooth)** |
| **Target Role** | Engineering Characterization | **Verified Non-Bluetooth Port** | Ultra-Low-Cost Deployment |
| **Sampling Rate ($F_s$)**| $pprox 5,814	ext{ Hz}$ (paced) | **$pprox 9,614	ext{ Hz}$ (deterministic)** | $pprox 10,000	ext{ Hz}$ (timer ADC) |
| **Flash Consumption** | 275 KB (21%) | **5.5 KB (17%)** | $< 8	ext{ KB}$ |
| **SRAM Consumption** | 22.7 KB (6.9%) | **586 bytes (28.6%)** | $< 1	ext{ KB}$ |
| **Packet Validation** | >95% sustained PER | **100% (4/4 test suite)** | **Planned / Unverified** |

---

## 11. Future Work & Roadmap

- [x] **Reference Demodulator (ESP32)**: Complete 3-FSK Goertzel receiver with CRC-8 validation.
- [x] **Non-Bluetooth MCU Validation (Arduino Uno)**: Verified 8-bit AVR port with 100% packet decoding.
- [ ] **Ultra-Low-Cost MCU Port (CH32V003)**: Porting fixed-point Goertzel demodulator to sub-$0.15 RISC-V silicon (*Planned - Not yet verified*).
- [ ] **Web Audio Transmitter**: Browser-based HTML5/WebAudio interface for transmitting commands directly from mobile browsers without installing software.
- [ ] **Adaptive Channel Estimation**: Dynamic symbol rate scaling based on measured SNR.

---

## 12. License

This project is licensed under the **MIT License** - see the [LICENSE](LICENSE) file for details.
