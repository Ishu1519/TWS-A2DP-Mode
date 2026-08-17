# TWS-A2DP-Modem: Protocol Specification (v1.0)

This document defines the Physical (PHY) and Data-Link (MAC/Framing) layers of the TWS A2DP Audio Modem.

---

## 1. Physical Layer (PHY)

The modem uses **Ternary Frequency-Shift Keying (3-FSK)** with sparse tone allocation chosen to avoid harmonic interference, intermodulation products, and low-frequency noise.

### 1.1 Tone Frequency Allocation

| Symbol | Frequency ($f$) | Harmonic Relation | Primary Role |
| :---: | :---: | :---: | :--- |
| **0** | **700 Hz** | Fundamental | Base-3 low trit ($t=0$) |
| **1** | **1100 Hz** | Non-harmonic ($1.57 \times f_0$) | Base-3 mid trit ($t=1$) |
| **2** | **1700 Hz** | Non-harmonic ($2.43 \times f_0$) | Base-3 high trit ($t=2$) / Carrier / End Marker |

> [!NOTE]
> All three frequencies are non-integer multiples of each other, drastically reducing cross-tone harmonic interference through non-linear speaker amplifiers and low-bitrate SBC compression codecs.

### 1.2 Modulation Parameters

- **Audio Sample Rate ($F_{s,\text{TX}}$)**: $44,100\text{ Hz}$ (Standard A2DP audio DAC rate)
- **MCU Sampling Rate ($F_{s,\text{RX}}$)**: $\approx 5,800\text{ Hz}$ (Paced free-running ADC rate on ESP32)
- **Evaluation Block Size ($N$)**: $256\text{ samples}$ ($\approx 44.1\text{ ms}$ evaluation window)
- **Active Symbol Duration ($T_{\text{active}}$)**: $120\text{ ms}$
- **Guard Interval ($T_{\text{guard}}$)**: $20\text{ ms}$
- **Total Symbol Interval ($T_{\text{sym}}$)**: $140\text{ ms}$ ($\approx 7.14\text{ baud}$)
- **Carrier Preamble Lead-In**: $300\text{ ms} - 500\text{ ms}$ of continuous $1700\text{ Hz}$ (prevents A2DP buffer underrun and power-down modes).

---

## 2. Base-3 Trit Encoding (Byte Representation)

To maintain high noise margins while using 3 distinct frequencies, data is encoded in base-3 trits:
- Each 8-bit byte is divided into two 4-bit nibbles (High Nibble $N_H$, Low Nibble $N_L$, range $0 \le N \le 15$).
- Each 4-bit nibble is represented by 3 ternary trits ($t_2, t_1, t_0 \in \{0, 1, 2\}$) since $3^3 = 27 \ge 16$:

$$\text{Nibble} = t_2 \times 9 + t_1 \times 3 + t_0$$

- Therefore, **1 byte = 6 trits** (6 symbols).

### Trit Conversion Table (0 to 15)

| Nibble (Hex) | Trits ($t_2, t_1, t_0$) | Nibble (Hex) | Trits ($t_2, t_1, t_0$) |
| :---: | :---: | :---: | :---: |
| `0x0` | `0, 0, 0` | `0x8` | `0, 2, 2` |
| `0x1` | `0, 0, 1` | `0x9` | `1, 0, 0` |
| `0x2` | `0, 0, 2` | `0xA` | `1, 0, 1` |
| `0x3` | `0, 1, 0` | `0xB` | `1, 0, 2` |
| `0x4` | `0, 1, 1` | `0xC` | `1, 1, 0` |
| `0x5` | `0, 1, 2` | `0xD` | `1, 1, 1` |
| `0x6` | `0, 2, 0` | `0xE` | `1, 1, 2` |
| `0x7` | `0, 2, 1` | `0xF` | `1, 2, 0` |

---

## 3. Data-Link Layer (Frame Format)

A complete transmission frame consists of 5 distinct sections:

```
┌─────────────────┬────────────┬──────────────────────┬────────────┬────────────┐
│ Preamble Sync   │ Length (L) │ Payload (L bytes)    │ CRC-8      │ End Marker │
├─────────────────┼────────────┼──────────────────────┼────────────┼────────────┤
│ 6 trits         │ 6 trits    │ 6 * L trits          │ 6 trits    │ 1 trit     │
│ [2,0,1,0,1,2]   │ (1 byte)   │ (ASCII / Binary)     │ (1 byte)   │ [2]        │
└─────────────────┴────────────┴──────────────────────┴────────────┴────────────┘
```

1. **Preamble Sync (6 symbols)**:
   - Fixed sequence: `[Symbol 2, Symbol 0, Symbol 1, Symbol 0, Symbol 1, Symbol 2]`.
   - Used by the receiver to acquire symbol clock synchronization and frame boundary.
2. **Length Field (6 symbols = 1 byte)**:
   - Encodes unsigned payload length $1 \le L \le 64$.
3. **Payload Field ($6 \times L$ symbols)**:
   - Arbitrary ASCII commands (e.g. `HELLO`, `PING`, `STATUS?`, `RELAY=1`, `MOTOR=120`) or raw binary data.
4. **CRC-8 Integrity Field (6 symbols = 1 byte)**:
   - Standard CRC-8 (Polynomial: $x^8 + x^2 + x^1 + 1$ / `0x07`, Initial: `0x00`).
5. **End Marker (1 symbol)**:
   - Single burst of Symbol 2 ($1700\text{ Hz}$) confirming frame termination.

---

## 4. Throughput & Timing Characteristics

- **Symbol Period ($T_{\text{sym}}$)**: $140\text{ ms}$
- **Time per Encoded Byte**: $6 \times 140\text{ ms} = 840\text{ ms}$
- **Effective Payload Bitrate**:
  $$\text{Bitrate} = \frac{8\text{ bits}}{0.84\text{ s}} \approx 9.52\text{ bps}$$
- **Total Transmission Time for 5-byte packet (`HELLO`)**:
  - Preamble: $6 \times 140\text{ ms} = 0.84\text{ s}$
  - Length: $6 \times 140\text{ ms} = 0.84\text{ s}$
  - Payload: $5 \times 6 \times 140\text{ ms} = 4.20\text{ s}$
  - CRC-8: $6 \times 140\text{ ms} = 0.84\text{ s}$
  - End Marker: $1 \times 140\text{ ms} = 0.14\text{ s}$
  - Carrier buffer: $\approx 0.50\text{ s}$
  - **Total**: $\approx 7.36\text{ seconds}$ (yielding $\approx 4.35\text{ bps}$ net payload throughput including framing overhead).
