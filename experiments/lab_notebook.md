# Engineering Lab Notebook: TWS-A2DP-Modem Discoveries

This lab notebook chronologically records the key hardware discoveries, signal-processing roadblocks, and experimental breakthroughs made during the development of the TWS-to-MCU data modem.

---

## Entry 1: The 8.0 kHz Assumption vs. Reality

- **Initial Hypothesis**: We initially configured the microcontroller ADC and Goertzel filter coefficients assuming an $8.0\text{ kHz}$ sampling rate ($125\,\mu\text{s}$ per sample) with standard FreeRTOS software delays.
- **Observation**: Frequencies detected by the Goertzel filter were completely misaligned; a $1000\text{ Hz}$ test tone appeared at bin $k \approx 44$ instead of $k = 32$.
- **Measurement**: Using hardware timer counters (`micros()`) over $100,000$ consecutive `analogRead(34)` cycles, the actual sustained ADC sampling throughput on ESP32 was measured at **$\approx 5,814\text{ Hz}$** ($\approx 172\,\mu\text{s}$ per sample).
- **Resolution**: Recalculated all Goertzel filter parameters for $F_s = 5800.0\text{ Hz}$ with explicit microsecond hardware pacing.

---

## Entry 2: Block Size Investigation (256 vs. 512 Samples)

- **Test Setup**: Evaluated Goertzel power calculation with block sizes of $N = 128, 256, 512$.
  - At $F_s = 5800\text{ Hz}$, $N=128$ gives $\Delta f = 45.3\text{ Hz}$ resolution ($22\text{ ms}$ latency).
  - $N=256$ gives $\Delta f = 22.6\text{ Hz}$ resolution ($44.1\text{ ms}$ latency).
  - $N=512$ gives $\Delta f = 11.3\text{ Hz}$ resolution ($88.2\text{ ms}$ latency).
- **Finding**: $N=128$ suffered from spectral leakage between adjacent tones. $N=512$ caused excessive latency, making symbol transitions sluggish.
- **Decision**: **$N = 256$** was selected as the sweet spot, providing sharp frequency selectivity ($> 1000\times$ rejection) with responsive $44\text{ ms}$ evaluation windows.

---

## Entry 3: Cross-Frequency Rejection & Dominance Thresholding

- **Problem**: When transitioning between tones (e.g., $700\text{ Hz} \to 1100\text{ Hz}$), intermediate evaluation windows contained energy from both frequencies, causing spurious symbol detections.
- **Solution**: Implemented a **Dominance Ratio Threshold** ($P_{\text{primary}} / P_{\text{second}} \ge 2.2$).
  - If the ratio falls below $2.2$, the detector marks the window as `SYMBOL_NONE` (transition in progress).
  - In a continuous steady-state test with $1700\text{ Hz}$, the primary tone maintained **$99.4\%$ steady-state dominance**.

---

## Entry 4: The Persistent A2DP Stream Discovery

- **Problem**: Transmitting isolated audio bursts resulted in the first $300\text{ ms}$ of each packet being clipped or distorted.
- **Investigation**: Captured Bluetooth HCI packets and analog earbud output on an oscilloscope. The host OS powers down the A2DP stream when playback finishes. Reopening the audio pipeline incurs Bluetooth connection parameter updates, SBC codec buffer spin-up, and earbud DAC anti-pop soft ramp latency.
- **Breakthrough**: Maintained a continuous low-level carrier tone ($1700\text{ Hz}$) before and between data packets. This keeps the A2DP audio link warm, eliminates audio startup latency, and stabilized AGC.

---

## Entry 5: GGWave Bench Testing

- **Experiment**: Tested GGWave (Audible Fast and Audible Normal profiles) transmitted via Bluetooth A2DP to the TWS earbud.
- **Result**: While preamble sync occasionally triggered, payload decoding failed in $>80\%$ of attempts due to SBC subband quantization distortion across simultaneous multi-tone carriers.
- **Takeaway**: Multi-carrier protocols are fragile over compressed consumer audio links; a single-active-tone sparse FSK scheme is required.

---

## Entry 6: Ternary FSK & Symbol Clock Framing

- **Implementation**: Created the 3-tone FSK scheme ($700\text{ Hz}, 1100\text{ Hz}, 1700\text{ Hz}$) with base-3 trit encoding (6 trits per byte), preamble sync `[2, 0, 1, 0, 1, 2]`, length, payload, CRC-8, and end delimiter.
- **Initial Result**: $4/4$ controlled packet transmissions succeeded with $100\%$ CRC match on first hardware test.

---

## Entry 7: Timing Benchmarks & Integration Verification

- **Experiment**: Tested symbol durations from $60\text{ ms}$ up to $200\text{ ms}$.
  - $T_{\text{sym}} < 80\text{ ms}$: High Packet Error Rate (PER $> 25\%$) due to codec ringing and ADC window misalignment.
  - $T_{\text{sym}} = 140\text{ ms}$ ($120\text{ ms}$ active $+ 20\text{ ms}$ guard): **$>95\%$ packet success rate** across multi-hour stress testing.
  - Effective payload throughput: **$3.2 - 4.5\text{ bps}$** (net application data rate).
