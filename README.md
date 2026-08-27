# TWS-A2DP-Modem: Repurposing Cheap Earbuds as Wireless Acoustic/Electrical Front-Ends

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32%20(Reference)-orange.svg)](firmware/)
[![Platform: Arduino Uno](https://img.shields.io/badge/Platform-Arduino%20Uno%20(Verified)-blue.svg)](receivers/arduino-uno/)
[![Python: 3.8+](https://img.shields.io/badge/Python-3.8%2B-brightgreen.svg)](pc/)

> **A hardware-validated embedded acoustic/electrical data modem that repurposes low-cost True Wireless Stereo (TWS) Bluetooth earbuds into wireless data front-ends for microcontrollers without native Bluetooth.**

---

## 1. Overview & Core Concept

Standard microcontrollers (such as the ATmega328P or sub-$0.15 RISC-V chips) lack native Bluetooth or Wi-Fi connectivity. Adding dedicated wireless silicon increases BOM cost, board complexity, and regulatory overhead.

**TWS-A2DP-Modem** takes a radically different approach:
- A standard consumer Bluetooth TWS earbud (e.g., realme Buds, generic JL-chipset earbuds) acts as a **plug-and-play wireless A2DP receiver**.
- The PC or Smartphone transmits data as an **inaudible or sparse audio signal** over the standard Bluetooth A2DP audio profile.
- The earbud's analog speaker driver output is directly wired to the ADC of a host microcontroller through a simple passive resistor network.
- The microcontroller samples the signal, runs a real-time **Goertzel discrete Fourier transform**, extracts ternary symbols, and decodes packet payloads with **CRC-8 integrity verification**.

```
+------------------+         Bluetooth A2DP         +--------------------+
|  PC / Smartphone | ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~> |   TWS Earbud DAC   |
| (Python / Audio) |        (SBC/AAC Stream)        |  (realme / Generic)|
+------------------+                                +---------+----------+
                                                              | Analog SPK1
                                                              | (10kΩ Pulldown)
                                                              v
+------------------------------------------------------------------------+
|                      Target Microcontroller (ADC)                      |
|                                                                        |
|  [ Reference Engineering Platform ]   [ Verified Non-Bluetooth MCU ]   |
|         ESP32 Dev Module                      Arduino Uno (AVR)        |
|     (Dual-Core 240MHz, 32-bit)              (ATmega328P @ 16MHz)       |
|                                                                        |
|                   [ Future Ultra-Low-Cost Target ]                     |
|                         CH32V003 (RISC-V @ 48MHz)                      |
+------------------------------------------------------------------------+
```

---

## 2. Platform Roles: Reference vs. Non-Bluetooth Validation

It is crucial to clarify the architectural purpose of each supported hardware platform:

- **ESP32 (Reference Platform)**:
  Used during initial engineering research for rapid prototyping, continuous UART streaming, high-resolution timer instrumentation, and channel characterization.
- **Arduino Uno (Verified Non-Bluetooth Implementation)**:
  **The primary objective of this project is not to add Bluetooth to an ESP32, but to provide a wireless Bluetooth A2DP front-end for microcontrollers that do not have native Bluetooth.** The Arduino Uno validation proves that the 3-FSK Goertzel algorithm and packet framing run deterministically on resource-constrained 8-bit MCUs with minimal RAM and flash requirements.
- **Target Applicability**:
  The architecture is validated across 32-bit and 8-bit architectures, enabling wireless control for **many low-cost ADC-equipped MCUs with sufficient processing capability**.

---

## 3. Physical Layer (PHY) Specification

To overcome severe non-linear distortion, codec compression artifacts, and acoustic filtering present in cheap earbud amplifiers, the modem utilizes **Ternary Frequency-Shift Keying (3-FSK)**:

| Symbol | Carrier Frequency | Rationale & Harmonic Relationship |
| :---: | :---: | :--- |
| **0** | **700 Hz** | Base frequency; well above earbud bass high-pass roll-off. |
| **1** | **1100 Hz** | Non-harmonic ($1.57 	imes f_0$); immune to 2nd/3rd harmonics. |
| **2** | **1700 Hz** | Non-harmonic ($2.43 	imes f_0$); Preamble Sync, Carrier, End Marker. |

### Modulation & Timing Parameters
- **Trit Encoding**: Base-3 ternary representation (each 8-bit byte is split into two 4-bit nibbles; each nibble is encoded into 3 trits $ightarrow$ **6 trits per byte**).
- **Tone Duration**: $180	ext{ ms}$ (active audio burst with 5 ms Hann windowing).
- **Guard Gap**: $140	ext{ ms}$ (silence interval preventing inter-symbol interference and codec ring-down).
- **Symbol Period ($T_{	ext{sym}}$)**: $320	ext{ ms}$ ($pprox 3.125	ext{ baud}$).
- **Effective Bitrate**: $pprox 3.2 - 4.5	ext{ bps}$ net payload throughput including framing.

---

## 4. Data-Link Layer (Packet Framing)

All transmissions use robust structured framing with hardware CRC validation:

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
4. **CRC-8 Integrity**: CRC-8-CCITT (polynomial `0x07`, init `0x00`) detects any bit/symbol corruption.
5. **End Marker**: Single Symbol 2 burst confirming clean frame termination.

---

## 5. Non-Bluetooth MCU Validation (Arduino Uno)

> [!IMPORTANT]
> **Arduino Uno validation proves the concept is not ESP32-specific.**

The full packet modem has been demonstrated and verified on a completely non-Bluetooth **Arduino Uno (ATmega328P @ 16 MHz)** on pin `A0`.

### Measured Arduino Uno Performance
- **Sustained Sampling Rate ($F_s$)**: Measured at **`9,614 Hz`** (deterministic $104\,\mu	ext{s}$ ADC loop).
- **Signal-to-Noise Ratio**: Idle floor $V_{pp} \le 2$ counts ($< 10	ext{ mV}$) vs. active tone $V_{pp} pprox 129$ counts ($pprox 630	ext{ mV}$ pk-pk).
- **Memory Footprint**:
  - **Flash Memory**: `5,500 bytes` (**17.0%** of 32 KB)
  - **SRAM**: `586 bytes` (**28.6%** of 2 KB)
  - **Heap Allocation**: `0 bytes` (100% deterministic static buffers)
- **Integration Test Suite**: **`4 / 4` test packets validated (100% success, 0 missed packets, 0 CRC failures, 0 false triggers)** for `HELLO`, `PING`, `STATUS?`, and `RELAY=1`.

*(See detailed validation logs and charts in [docs/arduino_uno_validation.md](docs/arduino_uno_validation.md) and sketch source in [receivers/arduino-uno/](receivers/arduino-uno/)).*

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
> **Bridge-Tied Load (BTL) Warning**: Earbud speaker drivers use differential H-bridge amplifiers. **SPK2 is an active output, NOT ground.** Connecting SPK2 to MCU GND will short the earbud output stage. Always connect earbud **GND** to MCU GND and leave SPK2 floating.

*(See full schematic details in [docs/hardware_schematic.md](docs/hardware_schematic.md)).*

---

## 7. Repository Structure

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
├── receivers/                      # Microcontroller receiver ports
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

## 8. Quick Start Guide

### Step 1: Install Python Host Dependencies
```bash
cd pc
pip install -r requirements.txt
```

### Step 2: Run Verification Suite
```bash
python verify_suite.py
```

### Step 3: Flash Your Receiver

**For Arduino Uno (Non-Bluetooth Receiver):**
Open [`receivers/arduino-uno/packet_receiver/packet_receiver.ino`](receivers/arduino-uno/packet_receiver/packet_receiver.ino) in the Arduino IDE or compile via Arduino CLI:
```bash
arduino-cli compile --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
arduino-cli upload -p <COM_PORT> --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
```

**For ESP32 (Reference Engineering Receiver):**
```bash
cd ../firmware
pio run --target upload
```

### Step 4: Transmit Commands Over Bluetooth A2DP
Pair your TWS earbud to your PC/Phone via Bluetooth, find the audio device index, and send commands:
```bash
cd ../pc
python modem_tx.py --list-devices
python modem_tx.py "HELLO" -d <DEVICE_INDEX>
```

---

## 9. Platform Comparison Matrix

| Feature | ESP32 Reference Receiver | Arduino Uno Receiver | Future Target (CH32V003) |
| :--- | :--- | :--- | :--- |
| **Architecture** | 32-bit Xtensa Dual-Core @ 240 MHz | **8-bit AVR ATmega328P @ 16 MHz** | 32-bit RISC-V @ 48 MHz |
| **Native Wireless** | Wi-Fi / Bluetooth onboard | **None (Non-Bluetooth)** | **None (Non-Bluetooth)** |
| **Target Role** | Engineering Characterization | **Verified Production Receiver** | Ultra-Low-Cost Deployment |
| **Sampling Rate ($F_s$)**| $pprox 5,814	ext{ Hz}$ (paced) | **$pprox 9,614	ext{ Hz}$ (free-running)** | $pprox 10,000	ext{ Hz}$ (timer ADC) |
| **Flash Consumption** | 275 KB (21%) | **5.5 KB (17%)** | $< 8	ext{ KB}$ |
| **SRAM Consumption** | 22.7 KB (6.9%) | **586 bytes (28.6%)** | $< 1	ext{ KB}$ |
| **Packet Validation** | >95% sustained PER | **100% (4/4 test suite)** | Planned |

---

## 10. Future Work & Roadmap

- [x] **Reference Demodulator (ESP32)**: Complete 3-FSK Goertzel receiver with CRC-8 validation.
- [x] **Non-Bluetooth MCU Validation (Arduino Uno)**: Verified 8-bit AVR port with 100% packet decoding.
- [ ] **Ultra-Low-Cost MCU Port (CH32V003)**: Porting fixed-point Goertzel demodulator to sub-$0.15 RISC-V silicon.
- [ ] **Web Audio Transmitter**: Browser-based HTML5/WebAudio interface for transmitting commands directly from mobile browsers without installing software.
- [ ] **Adaptive Channel Estimation**: Dynamic symbol rate scaling based on measured SNR.

---

## 11. License

This project is licensed under the **MIT License** - see the [LICENSE](LICENSE) file for details.
