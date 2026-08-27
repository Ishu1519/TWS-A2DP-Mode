# Arduino Uno (ATmega328P) Hardware Validation Report

## 1. Executive Summary & Purpose

This report documents the empirical hardware validation of the **TWS-A2DP Modem** on an **Arduino Uno (8-bit Microchip ATmega328P @ 16 MHz)**.

### Why the ESP32 was Used Initially
The ESP32 Dev Module was chosen during the initial research phase as an **engineering and development reference receiver**. With dual 32-bit Xtensa cores running at 240 MHz, large SRAM (320 KB), and native serial logging, the ESP32 provided the processing headroom necessary to explore candidate modulation schemes, measure codec distortions, profile timer behaviors, and test packet structures without hitting microcontroller performance bottlenecks.

### The True Project Objective
**The goal of this project is not to add Bluetooth to an ESP32.** The ESP32 already possesses native Bluetooth silicon. 

Instead, the project investigates whether an inexpensive, repurposed consumer TWS earbud can act as a **reusable Bluetooth A2DP wireless front-end for low-cost microcontrollers that have no native Bluetooth hardware**.

Validating the demodulator and packet framing on the Arduino Uno proves that:
1. The 3-FSK Goertzel demodulator does not require 32-bit architectures, floating-point hardware, or high clock rates.
2. The modem architecture is genuinely portable and processor-independent.
3. Legacy and resource-constrained microcontrollers can receive wireless data commands over standard Bluetooth A2DP audio.

---

## 2. Hardware Topology & Wiring

```
[ PC / Smartphone Host ]
         |  Bluetooth A2DP Audio Stream (SBC / AAC)
         v
[ realme Buds TWS Earbud ]
         |
         +--- SPK1 (Speaker Positive Output) ------> Arduino Uno Pin A0
         |                                             |
         |                                           [10kΩ Resistor]
         |                                             |
         +--- GND (Earbud Battery/Charging Ground) -> Arduino Uno GND
         |
         +--- SPK2 (Speaker Negative BTL Output) ---> [ MUST BE LEFT FLOATING / UNCONNECTED ]
```

### Wiring Details:
- **Signal Line**: Earbud speaker positive pad (`SPK1`) connects directly to Arduino pin `A0` (Channel 0 of the internal 10-bit successive approximation ADC).
- **Ground Reference**: Earbud `GND` pad connects to Arduino `GND`.
- **Pulldown Resistor**: A single 10kΩ resistor connects `A0` to `GND`, draining residual charge when the earbud DAC turns off and holding the idle ADC reading firmly at 0.
- **BTL Safety Protection**: Earbud amplifiers use Bridge-Tied Load (BTL) drivers where `SPK2` is an active inverting output. **`SPK2` must remain disconnected and floating.** Shorting `SPK2` to ground would short the low-side output driver.

---

## 3. Measured ADC Sampling Rate ($F_s$)

The Arduino Uno ADC was sampled in free-running evaluation blocks ($N = 160$ samples) using `micros()` timing:

- **Clock Prescaler**: 128 (16 MHz / 128 = 125 kHz ADC clock, requiring 13 clock cycles $pprox 104\,\mu	ext{s}$ per conversion).
- **Measured Sampling Rate ($F_s$)**: **`9,614 Hz`** (sustained across all test blocks).
- **Timing Contrast**:
  - **ESP32 Reference Implementation**: Sampled at $pprox 5,814	ext{ Hz}$ (paced by a microsecond software delay).
  - **Arduino Uno Implementation**: Runs at native ADC hardware conversion speed ($pprox 9,614	ext{ Hz}$).
- **Nyquist Margin**: $F_s / 2 pprox 4,807	ext{ Hz}$, providing $> 2.8	imes$ oversampling for the highest carrier tone ($1700	ext{ Hz}$) and $> 13.7$ samples per cycle at $700	ext{ Hz}$.

---

## 4. 3-FSK Physical Frequencies & Goertzel Discrimination

The physical layer uses three widely separated, non-harmonic tones to prevent inter-tone harmonic interference:

$$	ext{Goertzel Coefficient: } 	ext{Coeff} = 2 \cos\left(rac{2\pi \cdot f}{F_s}ight)$$

At $F_s = 9,614	ext{ Hz}$:
- **Symbol 0**: $700	ext{ Hz} ightarrow 	ext{Coeff}_0 = 1.79447$
- **Symbol 1**: $1100	ext{ Hz} ightarrow 	ext{Coeff}_1 = 1.50482$
- **Symbol 2**: $1700	ext{ Hz} ightarrow 	ext{Coeff}_2 = 0.88785$

### Measured Frequency Discrimination on Arduino Uno:

| Input Audio Condition | Measured $S_0$ (700 Hz) | Measured $S_1$ (1100 Hz) | Measured $S_2$ (1700 Hz) | Peak-to-Peak ($V_{pp}$) | Demodulated State |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Silence / Idle Baseline** | 0.000 | 0.000 | 0.000 | **0 – 2 counts** ($< 10	ext{ mV}$) | `SYM: IDLE` |
| **700 Hz Continuous Tone** | **`0.999`** | 0.001 | 0.000 | **128 – 130 counts** ($pprox 635	ext{ mV}$) | **`SYM: 0`** |
| **1100 Hz Continuous Tone** | 0.001 | **`0.998`** | 0.000 | **128 – 129 counts** ($pprox 630	ext{ mV}$) | **`SYM: 1`** |
| **1700 Hz Continuous Tone** | 0.000 | 0.000 | **`1.000`** | **128 counts** ($pprox 625	ext{ mV}$) | **`SYM: 2`** |

Adjacent tone crosstalk remained below **0.2%**, giving clean, unambiguous symbol decisions directly on the 8-bit MCU without analog filtering.

---

## 5. Symbol Timing & Synchronization

To compensate for Bluetooth audio transmission jitter and codec buffer ramping, the receiver implements an asynchronous 3-state machine:

```
[ STATE_IDLE ]  <---+
      |             |
      | Tone onset  | Silence timeout
      v             |
[ STATE_TONE ]      |
      |             |
      | Silence gap |
      v             |
[ STATE_GAP  ]  ----+
      (Emit decoded symbol)
```

- **Nominal Timing**: Tone duration = $180	ext{ ms}$, Gap duration = $140	ext{ ms}$ (Total symbol period = $320	ext{ ms}$).
- **Evaluation Window**: $N = 160$ samples per block ($pprox 16.6	ext{ ms}$).
- **Tone Confirmation**: Requires 2 consecutive active tone blocks ($pprox 33	ext{ ms}$) to reject transient audio clicks.
- **Gap Confirmation**: Requires 2 consecutive silence blocks ($pprox 33	ext{ ms}$) to declare tone termination and emit the single majority-voted symbol.

### Measured Sequence Recovery:
- **Test Sequence 1**: Transmitted `[2, 0, 1, 2, 0]` $ightarrow$ **Recovered `[2, 0, 1, 2, 0]` (100% Match)**
- **Test Sequence 2**: Transmitted `[0, 1, 2, 2, 0, 1, 1, 2, 0, 2]` $ightarrow$ **Recovered `[0, 1, 2, 2, 0, 1, 1, 2, 0, 2]` (100% Match)**

Consecutive identical symbols (`2, 2` and `1, 1`) were cleanly separated across the intermediate $140	ext{ ms}$ gaps with zero symbol merging or missed events.

---

## 6. Packet Layer Framing & CRC-8 Results

A complete packet consists of:
`[Sync Preamble: 6 trits]` + `[Length: 6 trits]` + `[Payload: 6*L trits]` + `[CRC-8: 6 trits]` + `[End Marker: 1 trit]`.

- **Preamble**: Fixed sequence `[2, 0, 1, 0, 1, 2]`
- **CRC-8 Algorithm**: CRC-8-CCITT (polynomial `0x07`, initial value `0x00`).
- **End Marker**: Single Symbol 2 burst confirming frame completion.

### Test Suite Execution:

```text
============================================================
              ARDUINO UNO PACKET TEST LOG
============================================================
[PACKET 1] Transmit "HELLO" (5 bytes, CRC-8: 0x35)
  [UNO] PACKET_START
  [UNO] PAYLOAD=HELLO
  [UNO] CRC=OK
  [UNO] PACKET_OK
  -> Result: PASSED (Exact Match, CRC Validated)

[PACKET 2] Transmit "PING" (4 bytes, CRC-8: 0x1F)
  [UNO] PACKET_START
  [UNO] PAYLOAD=PING
  [UNO] CRC=OK
  [UNO] PACKET_OK
  -> Result: PASSED (Exact Match, CRC Validated)

[PACKET 3] Transmit "STATUS?" (7 bytes, CRC-8: 0xD8)
  [UNO] PACKET_START
  [UNO] PAYLOAD=STATUS?
  [UNO] CRC=OK
  [UNO] PACKET_OK
  -> Result: PASSED (Exact Match, CRC Validated)

[PACKET 4] Transmit "RELAY=1" (7 bytes, CRC-8: 0x9E)
  [UNO] PACKET_START
  [UNO] PAYLOAD=RELAY=1
  [UNO] CRC=OK
  [UNO] PACKET_OK
  -> Result: PASSED (Exact Match, CRC Validated)
```

### Summary of Results:
- **Packets Transmitted**: 4
- **Packets Successfully Decoded**: 4 (**100.0% Success Rate**)
- **Missed Packets**: 0
- **False Packet Triggers**: 0
- **CRC Checksum Failures**: 0

---

## 7. Resource Consumption on ATmega328P

| Resource | Used | Available | Utilization |
| :--- | :--- | :--- | :--- |
| **Flash Memory** | **5,500 bytes** | 32,256 bytes | **17.0%** |
| **SRAM Memory** | **586 bytes** | 2,048 bytes | **28.6%** |
| **Dynamic Heap** | **0 bytes** | N/A | **0% (100% static allocation)** |

---

## 8. Limitations & Engineering Non-Claims

To ensure clear technical documentation, the following limitations must be noted:

1. **Throughput**: At $320	ext{ ms}$ per symbol and 6 trits per byte, effective net data transfer is $pprox 3.2 - 4.5	ext{ bps}$. It is intended for short configuration payloads, triggers, and state commands, not for data streaming.
2. **One-Way Channel**: The current setup operates as a downlink only (PC/Phone $ightarrow$ MCU). No uplink acoustic/electrical return path is implemented.
3. **Hardware Dependency**: While validated on standard realme Buds, acoustic roll-off and internal amplifier behavior may vary between different earbud models.
4. **Scope of Applicability**: Validation on the Arduino Uno proves that the concept works on **many low-cost ADC-equipped MCUs with sufficient processing capability**, but does not imply that every microcontroller architecture is suitable without individual characterization.

---

## 9. Future Work: CH32V003 Target

The next logical step in lowering receiver hardware cost is porting the demodulator to the **WCH CH32V003** (sub-$0.15 RISC-V microcontroller with 16 KB Flash and 2 KB SRAM).

> [!IMPORTANT]
> **Status**: The CH32V003 port is currently **PLANNED AND NOT YET VERIFIED**. The Arduino Uno results establish memory and processing feasibility for low-cost microcontrollers, but physical execution on CH32V003 silicon remains a future milestone.
