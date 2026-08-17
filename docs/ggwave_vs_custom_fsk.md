# Comparative Analysis: GGWave vs. Custom 3-Tone FSK on TWS Channels

This document summarizes empirical tests comparing the popular [GGWave](https://github.com/ggerganov/ggwave) sound data library against our custom sparse 3-tone FSK protocol when routed through a real Bluetooth TWS audio channel.

---

## 1. Executive Summary

| Metric | GGWave (Audible Fast / Normal) | Custom Sparse 3-Tone FSK |
| :--- | :--- | :--- |
| **Modulation** | Multi-tone FSK / OFDM (Multiple sub-carriers) | Sparse Ternary 3-FSK (Single active tone) |
| **Frequencies** | 16–32 tones ($1.5\text{ kHz} - 4.5\text{ kHz}$) | 3 orthogonal tones ($700\text{ Hz}$, $1100\text{ Hz}$, $1700\text{ Hz}$) |
| **Channel Tested** | PC -> Bluetooth A2DP -> TWS -> ADC | PC -> Bluetooth A2DP -> TWS -> ADC |
| **Sync Acquisition** | Intermittent ($\approx 50\% - 70\%$) | Reliable ($> 98\%$) |
| **Full Payload Decoding** | Failed / High Error Rate ($< 20\%$) | Highly Reliable ($> 95\%$) |
| **MCU Memory & CPU** | High (Requires full FFT + complex state tracking) | Low (< 5 KB RAM, light Goertzel filter bank) |
| **A2DP Codec Tolerance** | Sensitive to SBC subband phase distortion | High tolerance to SBC/AAC compression |

---

## 2. Why GGWave Struggled on the TWS Channel

[GGWave](https://github.com/ggerganov/ggwave) is an exceptional protocol engineered for acoustic air-gap transmission via microphones and speakers. However, routing its multi-tone audio through a Bluetooth A2DP link into a direct microcontroller ADC revealed several critical failure points:

### 2.1 SBC Subband Quantization & Phase Distortion
GGWave utilizes tightly packed frequency bins across multiple simultaneous carriers. The Bluetooth SBC (Subband Codec) applies adaptive bit allocation across 8 subbands. When multi-tone audio is compressed, weaker tones within a subband are heavily quantized or suppressed due to psychoacoustic masking thresholds, corrupting the simultaneous frequency constellation.

### 2.2 TWS Speaker Output Equalization & Distortion
Consumer TWS earbuds include internal DSP hardware equalization (bass boost, high-shelf limiting, dynamic range compression / DRC). When complex multi-tone waveforms are amplified by the earbud SoC, non-linear intermodulation products appear between adjacent GGWave bins, causing frequent bin-detection errors.

### 2.3 Frame Synchronization vs. Full Payload Failure
In bench testing, GGWave would frequently trigger its preamble detection (reporting sound detected), but would fail to decode the full payload due to single-symbol errors corrupting the Reed-Solomon error correction block.

---

## 3. Why Sparse 3-Tone FSK Succeeded

Our custom modem was purpose-built around the limitations of low-cost Bluetooth audio hardware:

1. **Single-Tone Dominance**: Only one frequency is active at any instant. This eliminates intermodulation distortion in the earbud's Class-D amplifier.
2. **Wide Frequency Spacing**: $700\text{ Hz}$, $1100\text{ Hz}$, and $1700\text{ Hz}$ are widely separated ($\Delta f \ge 400\text{ Hz}$), providing $> 1000\times$ cross-talk rejection in the Goertzel filter bank.
3. **Non-Harmonic Tones**: None of the three frequencies is an integer harmonic of another ($1100/700 \approx 1.57$, $1700/700 \approx 2.43$, $1700/1100 \approx 1.55$), ensuring amplifier harmonic distortion products do not trigger false symbols.
4. **Symbol-Clock Lock**: Locking the symbol timing grid upon preamble detection allows deterministic symbol integration even in the presence of noise and volume variations.
