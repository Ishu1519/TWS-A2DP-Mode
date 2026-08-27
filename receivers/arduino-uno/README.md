# Arduino Uno (ATmega328P) Receiver Implementation

This directory contains verified Arduino Uno receiver implementations for the **TWS-A2DP Audio Modem**.

---

## 1. Motivation & Architecture

While the **ESP32** serves as the initial reference/engineering platform for testing and characterization, the primary architectural goal of this project is to use a repurposed TWS earbud as a **Bluetooth A2DP wireless front-end for microcontrollers that do not have native Bluetooth hardware**.

The Arduino Uno (8-bit AVR ATmega328P @ 16 MHz) proves that:
1. The 3-FSK Goertzel demodulator and packet framing do not require 32-bit hardware or high clock speeds.
2. The concept is completely vendor- and architecture-agnostic.
3. Repurposed consumer TWS hardware can bring wireless Bluetooth control to legacy 8-bit microcontrollers.

---

## 2. Hardware Wiring

```text
[ TWS Earbud (realme Buds) ]                  [ Arduino Uno (ATmega328P) ]
       SPK1 (Positive Output) --------------> Pin A0 (ADC Input)
                                                |
                                              [10kΩ Resistor]
                                                |
       GND (Ground) ------------------------> GND (Arduino Ground)

       SPK2 (Negative Output) --------------> [ DO NOT CONNECT / FLOATING ]
```

> [!CAUTION]
> **BTL (Bridge-Tied Load) Protection**: Earbud speaker terminals operate with differential BTL drivers. Connect only **SPK1** to `A0` and earbud **GND** to Arduino `GND`. **Never connect SPK2 to GND**, as shorting the active low-side amplifier output to ground may damage the earbud power stage.

---

## 3. Sketches Overview

| Sketch Directory | Purpose | Description |
| :--- | :--- | :--- |
| [`tone_detector/`](tone_detector/tone_detector.ino) | Raw Tone Benchmark | Free-running ADC sampling, continuous $F_s$ measurement ($pprox 9,614	ext{ Hz}$), normalized power calculation ($S_0, S_1, S_2$), and instantaneous symbol classification. |
| [`symbol_sync/`](symbol_sync/symbol_sync.ino) | Symbol Timing Sync | Three-state (`IDLE` $\leftrightarrow$ `TONE` $\leftrightarrow$ `GAP`) symbol timing synchronizer for $180	ext{ ms}$ tone / $140	ext{ ms}$ gap symbol streams. |
| [`packet_receiver/`](packet_receiver/packet_receiver.ino) | **Complete Packet Modem** | Full production receiver with preamble sync (`[2,0,1,0,1,2]`), length parsing, 6-trit/byte decoding, CRC-8-CCITT verification, and end-marker validation. |

---

## 4. Resource Footprint (Arduino Uno)

| Resource | Used | Total Available | Percentage |
| :--- | :--- | :--- | :--- |
| **Flash Memory** | ~5,500 bytes | 32,256 bytes | **17.0%** |
| **SRAM Memory** | ~586 bytes | 2,048 bytes | **28.6%** |
| **Dynamic Heap** | 0 bytes | N/A | **0% (100% static buffers)** |

---

## 5. Measured Performance

- **ADC Sampling Rate ($F_s$)**: Measured at **`9,614 Hz`** (~104 µs per sample, ADC prescaler = 128).
- **Signal-to-Noise Ratio**:
  - Idle noise floor: $V_{pp} \le 2$ counts ($< 10	ext{ mV}$).
  - Active tone amplitude: $V_{pp} pprox 129$ counts ($pprox 630	ext{ mV}$ peak-to-peak centered at $\sim 615	ext{ mV}$ DC bias).
- **Packet Validation (4/4 test suite)**:
  - `HELLO` $ightarrow$ `CRC=OK` (PASS)
  - `PING` $ightarrow$ `CRC=OK` (PASS)
  - `STATUS?` $ightarrow$ `CRC=OK` (PASS)
  - `RELAY=1` $ightarrow$ `CRC=OK` (PASS)
  - **Packet Loss**: `0%`
  - **CRC Error Rate**: `0%`
  - **False Packet Triggers**: `0`

---

## 6. How to Build & Flash

Using the **Arduino CLI**:
```bash
arduino-cli compile --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
arduino-cli upload -p <PORT> --fqbn arduino:avr:uno receivers/arduino-uno/packet_receiver
```

Or open [`packet_receiver/packet_receiver.ino`](packet_receiver/packet_receiver.ino) in the standard Arduino IDE, select **Arduino Uno**, and click **Upload**.
