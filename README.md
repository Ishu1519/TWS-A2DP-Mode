# TWS-A2DP-Modem

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Build Status](https://img.shields.io/badge/Firmware-PlatformIO%20Passing-brightgreen.svg)]()
[![DSP Verification](https://img.shields.io/badge/Verification-100%25%20Passing-brightgreen.svg)]()
[![Modulation](https://img.shields.io/badge/Modulation-Sparse%203--FSK-orange.svg)]()

> **"Turn a dead TWS earbud into a DIY Bluetooth data module for microcontrollers."**

TWS-A2DP-Modem repurposes ubiquitous, discarded Bluetooth TWS (True Wireless Stereo) earbuds into unidirectional wireless data receivers for microcontrollers without requiring native Bluetooth hardware, BLE stacks, or dedicated wireless transceivers on the MCU.

---

## Architecture Overview

```
 ┌──────────────┐
 │ Phone / PC   │
 └──────┬───────┘
        │  Bluetooth A2DP Audio Stream (SBC / AAC)
        ▼
 ┌──────────────┐
 │ TWS Receiver │ (Repurposed Earbud SoC)
 └──────┬───────┘
        │  Analog Speaker Output (SPK1 / Bridge-Tied Load)
        ▼
 ┌──────────────┐
 │ MCU ADC Pin  │ (Voltage Divider Attenuated, e.g. GPIO34 @ ~5.8 kHz)
 └──────┬───────┘
        │  Sampled Time-Domain Signal
        ▼
 ┌──────────────────────┐
 │ Custom FSK Decoder   │ (Goertzel Filter Bank: 700 / 1100 / 1700 Hz)
 └──────┬───────────────┘
        │  Ternary Symbols (Trits)
        ▼
 ┌──────────────────────┐
 │ Packet Framing & CRC │ (Preamble Sync + Length + Payload + CRC-8)
 └──────┬───────────────┘
        │  Validated Application Data
        ▼
 ┌──────────────────────┐
 │ UART / GPIO / Logic  │ (Generic Command Execution & Telemetry)
 └──────────────────────┘
```

### The Concept: "No Bluetooth MCU Required"
Standard Bluetooth modules (e.g. HC-05, ESP32 BLE, nRF52) require dedicated silicon, RF certification, or complex protocol stacks. By treating standard **Bluetooth A2DP audio** as the physical transport, any basic microcontroller equipped with an ADC and a small Goertzel filter bank can receive wireless commands from any smartphone or PC.

> [!IMPORTANT]
> **Key Architecture Clarifications**:
> - **Bluetooth Audio Modem, NOT SPP**: This is an acoustic/analog audio FSK modem operating over Bluetooth A2DP audio profiles. It does **not** implement Bluetooth Serial Port Profile (SPP) or RFCOMM, and does not replace an HC-05 in protocol terms.
> - **Verified Communication Path**: The currently implemented and verified path is **unidirectional downlink** (`PC / Phone -> Bluetooth A2DP -> TWS Earbud -> MCU ADC`). Uplink telemetry is listed as future experimental research.
> - **Empirical Verification Scope**: Controlled laboratory tests demonstrated 4/4 (100%) packet delivery, and larger integration testing achieved >95% success rate on the tested hardware path. The system is designed for robust low-rate telemetry and control, not real-time high-throughput streaming.

---

## 1. Why This Exists

Billions of cheap TWS earbuds are discarded annually due to single-point failures:
- A worn-out $30\text{ mAh}$ earbud battery
- A damaged microphone capsule or lost charging case
- A missing left or right twin

Underneath the plastic casing, every TWS earbud contains a complete, FCC-certified Bluetooth receiver, a baseband DSP, a digital-to-analog converter (DAC), and a speaker amplifier. Instead of throwing them into e-waste, this project taps the analog speaker output and uses audio Frequency-Shift Keying (FSK) to send telemetry and control commands directly to microcontrollers.

---

## 2. Hardware & Wiring

```
                         TWS Earbud
                  ┌──────────────────────┐
                  │                      │
                  │   [ Bluetooth SoC ]  │
                  │          │           │
                  │   [ Audio Amp ]      │
                  │     │          │     │
                  └─────┼──────────┼─────┘
             SPK1 (+) ──┘          └── SPK2 (-) [DO NOT CONNECT!]
                │
                │
             ┌─────┐
             │ 10k │ R1 (Top)
             └─────┘
                │
                ├──────────────────────► MCU ADC Input (e.g. ESP32 GPIO34)
                │
             ┌─────┐
             │ 10k │ R2 (Bottom)
             └─────┘
                │
                ▼
TWS GND ───────────────────────────────► MCU Common Ground
```

### Tested Wiring Specification

| Node / Terminal | Resistor Network | MCU Connection | Description |
| :--- | :--- | :--- | :--- |
| **TWS SPK1 (+)** | To top of $10\text{k}\Omega$ ($R_1$) | — | Earbud analog speaker output |
| **Divider Center Node** | Between $R_1$ ($10\text{k}\Omega$) & $R_2$ ($10\text{k}\Omega$) | **GPIO34 (ADC1_CH6)** | Attenuated input ($V_{pp} \approx 0.4\text{V} - 0.8\text{V}$) |
| **Divider Bottom** | Bottom of $R_2$ ($10\text{k}\Omega$) | **GND** | Ground reference for divider |
| **TWS Battery/Module GND** | Direct connection | **MCU GND** | Common ground reference |
| **TWS SPK2 (-)** | **LEAVE FLOATING** | **DO NOT CONNECT** | Differential amplifier terminal |

> [!WARNING]
> **SPK2 is NOT MCU Ground!**
> Modern TWS earbuds use **Bridge-Tied Load (BTL)** output amplifiers where both `SPK1` and `SPK2` actively drive opposite phases around a virtual $V_{DD}/2$ bias. Connecting `SPK2` to MCU ground shorts the negative half-bridge directly to 0V, causing massive distortion, overheating, and potential damage to the earbud SoC. Connect only `SPK1` and take single-ended readings against the earbud battery ground.

---

## 3. Proven Signal Chain

```
[ PC / Phone ] ──(BT A2DP)──► [ TWS Receiver ] ──(Analog SPK)──► [ Divider / ADC ] ──► [ FSK Demod ] ──► [ Packet CRC ]
```

1. **PC / Phone Host**: Generates 3-tone FSK audio via `pc/modem_tx.py` and streams it over the standard Bluetooth A2DP audio device.
2. **Bluetooth A2DP Link**: Compresses audio via SBC/AAC and transmits it over 2.4 GHz RF to the paired earbud.
3. **TWS Receiver**: Decodes the A2DP stream and drives the speaker pins via its internal DAC and Class-D/AB audio amp.
4. **Voltage Divider**: Scales the $1.6\text{V}_{pp}$ signal to safely fit within the linear $0\text{V} - 1.8\text{V}$ range of the MCU ADC.
5. **MCU ADC Sampling**: The microcontroller samples the audio waveform at $\approx 5.8\text{ kHz}$ with hardware timer pacing.
6. **Goertzel Demodulator**: A bank of three discrete Goertzel filters detects the presence and power of the three tones.
7. **Packet Decoder**: Identifies the preamble sync pattern, locks the symbol timing grid, unpacks base-3 trits into bytes, and verifies the CRC-8 checksum.

---

## 4. Physical Layer (PHY)

The modem utilizes **Sparse Ternary Frequency-Shift Keying (3-FSK)** with wide, non-harmonic tone spacing:

| Symbol | Frequency ($f$) | Role | Dominance Threshold |
| :---: | :---: | :--- | :---: |
| **0** | **700 Hz** | Base-3 low trit ($t=0$) | $P_0 / P_{\text{other}} \ge 2.2$ |
| **1** | **1100 Hz** | Base-3 mid trit ($t=1$) | $P_1 / P_{\text{other}} \ge 2.2$ |
| **2** | **1700 Hz** | Base-3 high trit ($t=2$) / Carrier / End Marker | $P_2 / P_{\text{other}} \ge 2.2$ |

- **Non-Harmonic Spacing**: $1100 / 700 \approx 1.57$, $1700 / 700 \approx 2.43$, and $1700 / 1100 \approx 1.55$. This guarantees that non-linear distortion harmonics from the earbud amplifier or SBC codec cannot trigger false symbol detections.
- **Symbol Duration**: $120\text{ ms}$ active tone $+ 20\text{ ms}$ guard interval ($T_{\text{sym}} = 140\text{ ms}$, $\approx 7.14\text{ baud}$).

---

## 5. Data-Link Layer & Framing

Packets are framed into structured byte sequences encoded into base-3 trits:

```
┌─────────────────┬────────────┬──────────────────────┬────────────┬────────────┐
│ Preamble Sync   │ Length (L) │ Payload (L bytes)    │ CRC-8      │ End Marker │
├─────────────────┼────────────┼──────────────────────┼────────────┼────────────┤
│ 6 trits         │ 6 trits    │ 6 * L trits          │ 6 trits    │ 1 trit     │
│ [2,0,1,0,1,2]   │ (1 byte)   │ (ASCII / Binary)     │ (1 byte)   │ [2]        │
└─────────────────┴────────────┴──────────────────────┴────────────┴────────────┘
```

- **Trit Encoding**: Each 8-bit byte is split into two 4-bit nibbles, each encoded as 3 trits ($3^3 = 27 \ge 16$). Total: **6 trits per byte**.
- **Preamble Sync**: Fixed sequence `[2, 0, 1, 0, 1, 2]` locks symbol clock synchronization.
- **Length**: 1 byte ($1 \le L \le 64$).
- **Payload**: $L$ bytes of ASCII text or binary payload.
- **CRC-8**: Polynomial $x^8 + x^2 + x^1 + 1$ (`0x07`, Init: `0x00`).
- **End Marker**: Single Symbol 2 burst.

---

## 6. Why Not GGWave? (Engineering Comparison)

During early experimentation, we evaluated the popular [GGWave](https://github.com/ggerganov/ggwave) acoustic data library over the direct TWS-to-ADC link.

```
                           GGWave vs. Custom 3-Tone FSK
┌──────────────────────────────────────┬──────────────────────────────────────┐
│ GGWave (Multi-Tone OFDM / FSK)       │ Custom Sparse 3-Tone FSK             │
├──────────────────────────────────────┼──────────────────────────────────────┤
│ ❌ 16–32 tightly spaced tones        │ ✔️ 3 widely spaced orthogonal tones  │
│ ❌ High SBC subband phase distortion │ ✔️ High tolerance to SBC/AAC codec   │
│ ❌ Amplifier intermodulation spurs   │ ✔️ Zero intermodulation (1 tone max) │
│ ❌ Preamble synced, payload failed   │ ✔️ Complete payload decoded (>95%)   │
│ ❌ Heavy FFT & CPU requirements      │ ✔️ Ultra-light Goertzel (<5 KB RAM)  │
└──────────────────────────────────────┴──────────────────────────────────────┘
```

**Key Finding**: GGWave is engineered for air-gap acoustic microphones. When passed through a compressed Bluetooth A2DP codec and a low-cost earbud output amplifier, multi-carrier phase jitter and subband quantization caused frequent symbol dropouts. Our custom sparse 3-tone FSK protocol was substantially more robust on this specific hardware channel. *(See [docs/ggwave_vs_custom_fsk.md](docs/ggwave_vs_custom_fsk.md) for full details).*

---

## 7. Measured Results & Verification

> [!NOTE]
> All results are empirical measurements from bench testing and hardware-in-the-loop validation.

- **3-Frequency Detector**: Verified with $> 1,000\times$ cross-talk rejection.
- **Continuous 1700 Hz Carrier**: **~99.4% steady-state dominance** in diagnostic tests.
- **Controlled Custom Modem Packets**: **4/4 successful (100%)** in initial bench trials.
- **Larger Integration Stress Testing**: **> 95% packet success rate** over extended multi-hour runs.
- **Effective Net Data Rate**: **$\approx 3.2 - 4.5\text{ bps}$** (including framing, preamble, and guard intervals).
- **Target Application Scope**: Optimized for reliable low-rate telemetry, parameter updates, and command execution, not for high-bandwidth streaming.

---

## 8. Channel Limitations & Physical Constraints

1. **Bluetooth A2DP Codec (SBC / AAC)**: Lossy psychoacoustic compression introduces quantization noise on rapid tone transients. Smooth 5 ms Hann windowing on symbol edges is applied to prevent spectral smearing.
2. **TWS DAC / Amp Filtering**: Cheap earbud amplifiers feature non-linear roll-off below 300 Hz and aggressive high-frequency filtering above 4 kHz. The $700 - 1700\text{ Hz}$ band represents the flattest region of the earbud output response.
3. **Inter-Symbol Interference (ISI)**: Symbol periods under $80\text{ ms}$ suffer from codec ring-down overlap. A $140\text{ ms}$ symbol period was selected to ensure $> 95\%$ reliability.
4. **Persistent Carrier Streaming**: When audio stops, the host OS and earbud enter a power-saving sleep state. Reopening the audio pipe incurs a $200 - 500\text{ ms}$ delay that truncates preambles. Playing a continuous low-level $1700\text{ Hz}$ carrier tone keeps the A2DP pipe warm and eliminates connection latency.

---

## 9. Experiments & Lab Notebook

The development of this modem involved several key engineering breakthroughs:

```
Timeline of Key Discoveries:
[ 8.0 kHz Assumption ] ──► [ Measured ~5.8 kHz ADC ] ──► [ 256-Sample Block Selection ]
          │
          ▼
[ Cross-Frequency Dominance Ratio ] ──► [ Persistent A2DP Carrier ] ──► [ GGWave vs. FSK ]
          │
          ▼
[ Clock-Locked 3-FSK Protocol ] ──► [ Timing & PER Optimization ] ──► [ >95% Success ]
```

1. **The 8.0 kHz Assumption**: Initial ADC timing assumed 8 kHz, causing severe Goertzel bin drift. Hardware timer profiling revealed actual sustained ADC throughput of **$\approx 5,814\text{ Hz}$**.
2. **256 vs. 512 Sample Investigation**: $N=256$ provided optimal frequency resolution ($\Delta f = 22.6\text{ Hz}$) with fast $44\text{ ms}$ window latency.
3. **Dominance Ratio Threshold**: Requiring $P_{\text{primary}} / P_{\text{second}} \ge 2.2$ eliminated false edge triggers during tone transitions.
4. **Persistent Stream Discovery**: Maintained continuous audio streaming to prevent Bluetooth sleep mode latency.
5. **GGWave Benchmark**: Empirically proved multi-carrier failure modes on compressed Bluetooth channels.
6. **Timing Benchmark**: Identified $140\text{ ms}$ symbol duration as the optimal trade-off between throughput and packet error rate.

*(Read the full chronological log in [experiments/lab_notebook.md](experiments/lab_notebook.md)).*

---

## 10. Repository Structure

```
TWS-A2DP-Modem/
├── firmware/                   # Reference microcontroller firmware (ESP32)
│   ├── platformio.ini          # PlatformIO project configuration
│   ├── include/
│   │   ├── fsk_config.h        # Physical layer frequencies & thresholds
│   │   ├── crc8.h              # CRC-8 CCITT algorithm
│   │   └── packet.h            # Packet structures & trit converters
│   └── src/
│       └── main.cpp            # Clocked Goertzel demodulator & command dispatcher
├── pc/                         # PC host utilities & Python tools
│   ├── requirements.txt        # Python dependencies
│   ├── audio_modem.py          # Core modulation & packet serialization library
│   ├── modem_tx.py             # Audio transmitter CLI tool
│   ├── modem_cli.py            # Interactive transmitter shell
│   ├── modem_rx_monitor.py     # Serial monitor & live PER calculator
│   └── verify_suite.py         # Automated DSP simulation & verification suite
├── docs/                       # In-depth technical documentation
│   ├── hardware_schematic.md   # Wiring diagrams & BTL output warnings
│   ├── protocol_spec.md        # Physical & Data-Link specification
│   ├── channel_analysis.md     # SBC/AAC codec & analog channel behavior
│   └── ggwave_vs_custom_fsk.md # GGWave comparison & test post-mortem
├── experiments/                # Research records & simulation scripts
│   └── lab_notebook.md         # Chronological development discoveries
├── results/                    # Benchmark data & logs
│   ├── benchmark_summary.md    # Measured metrics & PER tables
│   └── sample_logs.md          # Sample serial console captures
├── CONTRIBUTING.md             # Contribution guidelines
├── LICENSE                     # MIT License
└── README.md                   # Project overview & documentation
```

---

## 11. Quick Start Guide (Windows / Linux / macOS)

### Step 1: Install Python Dependencies
```powershell
cd pc
pip install -r requirements.txt
```

### Step 2: Run the Automated Verification Suite
Mathematically validates the entire modulation, simulated ADC resampling, Goertzel demodulator, and packet framing chain:
```powershell
python verify_suite.py
```

### Step 3: Compile and Flash ESP32 Receiver Firmware
Using PlatformIO Core:
```powershell
cd ../firmware
pio run --target upload
```

### Step 4: Pair TWS Earbud & Select Audio Device
1. Pair your repurposed TWS earbud to your PC/Phone via Bluetooth.
2. List available audio output devices to find your earbud's device index:
```powershell
cd ../pc
python modem_tx.py --list-devices
```

### Step 5: Transmit Commands
Send a single command to the earbud (replace `-d 1` with your earbud's audio device index):
```powershell
python modem_tx.py "PING" -d 1
```

Or launch the interactive transmitter console:
```powershell
python modem_cli.py -d 1
```

### Step 6: Monitor Receiver UART
In another terminal, monitor the ESP32 serial output (replace `COM3` with your port):
```powershell
python modem_rx_monitor.py -p COM3 -b 115200
```

---

## 12. Protocol Demonstration Commands

The reference receiver firmware includes built-in generic protocol demonstration handlers:

| Command Payload | Purpose | MCU Action / Response |
| :--- | :--- | :--- |
| `HELLO` | Connection handshake | `[RESP] HELLO_ACK: TWS Modem Ready` |
| `PING` | Round-trip latency test | `[RESP] PONG` |
| `STATUS?` | Telemetry query | `[RESP] STAT: PKT_TOTAL=N PKT_OK=M PER=X.X%` |
| `RELAY=1` | Generic binary state control | `[ACTION] Set generic relay state to 1` |
| `MOTOR=120` | Generic analog channel setpoint | `[ACTION] Set generic motor channel value to 120` |

*(Note: These commands demonstrate generic payload handling across the audio link and are agnostic of downstream actuator/sensor applications).*

---

## 13. Future Work & Roadmap

- [ ] **Adaptive Channel Estimation**: Dynamic symbol rate scaling based on measured SNR.
- [ ] **Dual-Tone (4-FSK / 8-FSK)**: Exploring higher bitrates on high-quality A2DP codecs (AAC/LDAC).
- [ ] **Web Audio Transmitter**: Browser-based HTML5/WebAudio transmitter for sending commands directly from mobile web browsers without installing software.
- [ ] **Microcontroller Ports**: Porting the reference Goertzel demodulator to ultra-low-cost MCUs (CH32V, STM32, RP2040, ATmega328P).
- [ ] **Bidirectional Acoustic Link**: Investigating uplink telemetry using a piezo/mic feedback channel.

---

## 14. License

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for details.
