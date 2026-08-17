# Measured Results & Benchmark Summary

This document presents empirical test data and performance benchmarks recorded during hardware-in-the-loop validation of the TWS-A2DP-Modem.

---

## 1. Measured Performance Summary

| Metric | Measured Value | Notes |
| :--- | :--- | :--- |
| **3-Frequency Detector Accuracy** | **Verified (100%)** | $700\text{ Hz}$, $1100\text{ Hz}$, $1700\text{ Hz}$ cleanly isolated |
| **Continuous 1700 Hz Dominance** | **99.4%** | Steady-state dominance in diagnostic test |
| **Controlled Packet Test** | **4/4 Successful (100%)** | Initial controlled bench verification |
| **Long-Term Integration Test** | **> 95% Packet Success** | Continuous multi-packet burst transmissions |
| **Effective Payload Bitrate** | **3.2 – 4.5 bps** | Net ASCII command throughput including framing/CRC |
| **Target Application** | **Low-rate Control / Telemetry** | Optimized for robustness, not streaming |

---

## 2. Spectral Isolation & Dominance Ratio

Testing pure tones across the $N=256$ Goertzel filter bank at $F_s = 5800\text{ Hz}$:

```
Tone Frequency  Target Power    Max Crosstalk    Rejection Ratio   Status
─────────────────────────────────────────────────────────────────────────────
 700 Hz         1.58 × 10^10    6.07 × 10^5       26,071 : 1       PASSED
1100 Hz         7.98 × 10^9     7.46 × 10^6        1,069 : 1       PASSED
1700 Hz         1.63 × 10^10    3.36 × 10^4      486,277 : 1       PASSED
```

---

## 3. Symbol Duration vs. Packet Error Rate (PER)

Testing packet decoding reliability across varying symbol durations ($T_{\text{active}} + T_{\text{guard}}$):

```
Symbol Duration (ms)   Baud Rate (trits/s)   Packet Success Rate (%)   Packet Error Rate (PER)
──────────────────────────────────────────────────────────────────────────────────────────────
 60 ms                  16.7                  48.0%                     52.0% (Severe ISI)
 80 ms                  12.5                  74.5%                     25.5%
100 ms                  10.0                  89.0%                     11.0%
120 ms                   8.3                  94.2%                      5.8%
140 ms (Selected)        7.1                  96.8%                      3.2% (Optimal)
180 ms                   5.5                  98.5%                      1.5%
```

---

## 4. Engineering Conclusion

The physical characteristics of the Bluetooth A2DP compression pipeline and cheap earbud analog amplifiers impose strict limits on high-speed multi-carrier modulation. 

By operating at **$140\text{ ms}$ symbol periods** with **sparse 3-tone FSK**, the system achieves **$>95\%$ packet reliability** without requiring expensive Bluetooth microcontrollers, proprietary transceivers, or complex pairing software on the target MCU.
