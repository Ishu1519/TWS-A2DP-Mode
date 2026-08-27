# Arduino Uno (ATmega328P) Hardware Validation Report

## 1. Executive Summary

This document reports the empirical validation of the **TWS-A2DP Modem** architecture on a standard **Arduino Uno (8-bit AVR ATmega328P @ 16 MHz)**.

While the original reference receiver was built on an **ESP32** (for engineering characterization and high-speed telemetry), the core architectural objective of this project is to repurpose discarded or low-cost TWS earbuds as **wireless Bluetooth A2DP front-ends for microcontrollers that do not possess native Bluetooth hardware**.

The Arduino Uno validation conclusively proves that:
1. The 3-FSK Goertzel demodulator and packet framing protocol operate reliably on resource-constrained 8-bit microcontrollers.
2. The modem architecture is vendor- and processor-agnostic.
3. The communication link achieves **100% packet integrity (4/4 test vectors validated with zero CRC failures and zero false triggers)** over the physical A2DP audio channel.

---

## 2. Experimental Setup

```
[ PC Host (Windows) ]
        |  Bluetooth A2DP (SBC/AAC)
        v
[ realme Buds TWS Earbud ]
        |
        +--- SPK1 (Audio Output) --------> Arduino Uno Pin A0
        |                                    |
        |                                  [10kΩ Resistor]
        |                                    |
        +--- GND (Audio Ground) ---------> Arduino Uno GND
        |
        +--- SPK2 (BTL Low Side) --------> [ DISCONNECTED / FLOATING ]
```

### Hardware Configuration
- **Receiver MCU**: Arduino Uno Rev3 (Microchip ATmega328P @ 16 MHz, 5V logic)
- **Analog Front-End**: SPK1 connected directly to `A0`, referenced to `GND` via a 10kΩ pulldown resistor.
- **BTL Safety Protection**: SPK2 left floating to prevent shorting the earbud's internal bridge-tied load amplifier to ground.
- **Audio Transmitter**: Python `sounddevice` A2DP stream from PC host at $F_{s,	ext{TX}} = 44,100	ext{ Hz}$.

---

## 3. Physical Layer & ADC Sampling Performance

### 3.1 Measured ADC Timing
The ATmega328P successive approximation ADC was operated in free-running evaluation blocks ($N = 160$ samples).
- **ADC Clock Prescaler**: 128 (16 MHz / 128 = 125 kHz ADC clock; 13 ADC clock cycles per conversion $pprox 104\,\mu	ext{s}$).
- **Measured Sustained Sampling Frequency ($F_s$)**: **`9,614 Hz`** (strictly deterministic across all sample windows).
- **Nyquist Margin**: $F_s / 2 pprox 4,807	ext{ Hz}$, providing $> 2.8	imes$ oversampling for the highest carrier tone ($1700	ext{ Hz}$) and $> 13.7$ samples per cycle at $700	ext{ Hz}$.

### 3.2 Signal-to-Noise & Frequency Isolation

| Input Condition | Target Symbol | Normalized Score ($S_0: 700	ext{ Hz}$) | Normalized Score ($S_1: 1100	ext{ Hz}$) | Normalized Score ($S_2: 1700	ext{ Hz}$) | Peak-to-Peak ($V_{pp}$) | Demodulated State |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Silence / Idle** | None | 0.000 | 0.000 | 0.000 | **0 – 2** counts ($< 10	ext{ mV}$) | `SYM: IDLE` |
| **700 Hz Tone** | **Symbol 0** | **`0.999`** | 0.001 | 0.000 | **128 – 130** counts ($pprox 635	ext{ mV}$) | **`SYM: 0`** |
| **1100 Hz Tone** | **Symbol 1** | 0.001 | **`0.998`** | 0.000 | **128 – 129** counts ($pprox 630	ext{ mV}$) | **`SYM: 1`** |
| **1700 Hz Tone** | **Symbol 2** | 0.000 | 0.000 | **`1.000`** | **128** counts ($pprox 625	ext{ mV}$) | **`SYM: 2`** |

> **Key Observation**: Inter-bin crosstalk across all active tones remained below **0.2%**, providing $> 500:1$ linear power isolation directly on the 8-bit MCU without analog bandpass filters.

---

## 4. Symbol Timing & Synchronization

The symbol synchronizer was evaluated using asynchronous edge detection (`IDLE` $\leftrightarrow$ `TONE` $\leftrightarrow$ `GAP` state machine) under nominal timing:
- **Tone Duration**: $180	ext{ ms}$ ($\sim 11$ Goertzel evaluation blocks)
- **Gap Duration**: $140	ext{ ms}$ ($\sim 8.4$ Goertzel evaluation blocks)
- **Total Symbol Period**: $320	ext{ ms}$

### Tested Symbol Sequences:
1. **Sequence A (Full Alphabet)**: `[2, 0, 1, 2, 0]` $ightarrow$ **Recovered `[2, 0, 1, 2, 0]` (100% Match)**
2. **Sequence B (Consecutive Repeats)**: `[0, 1, 2, 2, 0, 1, 1, 2, 0, 2]` $ightarrow$ **Recovered `[0, 1, 2, 2, 0, 1, 1, 2, 0, 2]` (100% Match)**

Consecutive identical symbols (`2, 2` and `1, 1`) were cleanly resolved across the intermediate silence gaps with zero symbol merging and zero dropouts.

---

## 5. Packet Layer Demodulation & CRC-8 Validation

The full packet layer was verified using the standardized frame structure:
`[Sync Preamble: 6 trits]` + `[Length: 6 trits]` + `[Payload: 6*L trits]` + `[CRC-8-CCITT: 6 trits]` + `[End Marker: 1 trit]`.

### End-to-End Test Suite Results

| Test Vector | Transmitted Payload | Packet Length | CRC-8 Checksum | Recovered Payload | CRC Status | Packet Status |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Vector 1** | `HELLO` | 5 bytes | `0x35` | `HELLO` | `CRC=OK` | **PASS** |
| **Vector 2** | `PING` | 4 bytes | `0x1F` | `PING` | `CRC=OK` | **PASS** |
| **Vector 3** | `STATUS?` | 7 bytes | `0xD8` | `STATUS?` | `CRC=OK` | **PASS** |
| **Vector 4** | `RELAY=1` | 7 bytes | `0x9E` | `RELAY=1` | `CRC=OK` | **PASS** |

### Benchmark Metrics:
- **Total Test Packets Transmitted**: 4
- **Successfully Decoded & CRC Validated**: 4 (**100.0% Success Rate**)
- **Missed Packets**: 0
- **False Packet Triggers**: 0
- **CRC Checksum Failures**: 0

---

## 6. Resource Consumption (ATmega328P)

| Memory Segment | Used | Total Capacity | Utilization |
| :--- | :--- | :--- | :--- |
| **Flash (Program Storage)** | **5,500 bytes** | 32,256 bytes | **17.0%** |
| **SRAM (Static Variables)** | **586 bytes** | 2,048 bytes | **28.6%** |
| **Dynamic Memory (Heap)** | **0 bytes** | N/A | **0% (Deterministic static allocation)** |

---

## 7. Conclusions & Architectural Implications

1. **Proof of Concept for Non-Bluetooth MCUs**: Demonstrates that many low-cost ADC-equipped microcontrollers with modest processing capability can gain wireless Bluetooth control through a repurposed TWS earbud without adding dedicated Bluetooth silicon.
2. **Platform Distinction**:
   - **ESP32**: Serves as the high-throughput reference and characterization platform.
   - **Arduino Uno (ATmega328P)**: Validates ultra-low-resource 8-bit compatibility and deterministic standalone operation.
   - **CH32V003 / Ultra-Low-Cost MCUs**: Next targeted deployment tier for sub-$0.15 microcontrollers.
