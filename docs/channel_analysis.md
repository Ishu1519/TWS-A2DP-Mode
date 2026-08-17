# Bluetooth A2DP & TWS Analog Channel Analysis

This document details the unique physical and compression constraints of using a consumer Bluetooth A2DP audio channel as a data transport medium.

---

## 1. The Channel Path Architecture

```
[ PC / Phone App ]
       │
       ▼ (Digital PCM, 44.1 kHz, 16-bit)
[ Host Bluetooth Stack ]
       │
       ▼ (Lossy SBC / AAC Compression)
[ Bluetooth RF Link (2.4 GHz GFSK/2-EDR) ]
       │
       ▼ (A2DP Packets)
[ TWS SoC Decoder (SBC/AAC -> PCM) ]
       │
       ▼ (Internal DAC, 16-bit)
[ TWS Audio Pre-Amp & Output Filter ]
       │
       ▼ (Analog Speaker Driver Pin SPK1)
[ 10k/10k Voltage Divider ]
       │
       ▼ (ADC Sampling @ ~5.8 kHz)
[ ESP32 Goertzel Demodulator ]
```

---

## 2. Key Physical Channel Constraints

### 2.1 Lossy Codec Artifacts (SBC / AAC)
Bluetooth A2DP streams are compressed in real time using psychoacoustic codecs (Subband Coding / SBC or Advanced Audio Coding / AAC):
- **MDCT & Polyphase Filterbanks**: SBC splits audio into 8 or 4 subbands and quantizes energy according to psychoacoustic masking. Rapid phase transitions or sharp step-functions produce pre-echo artifacts and spectral smearing.
- **Harmonic Distortion**: High-amplitude pure tones produce weak harmonic spurs. To prevent harmonic false-triggering, our modem chooses non-harmonic tones ($700\text{ Hz}$, $1100\text{ Hz}$, $1700\text{ Hz}$).

### 2.2 TWS Analog Path & Speaker Output Driver
- **Class-D / PWM Carrier Residue**: Cheap TWS earbud SoCs use filterless Class-D drivers. While high-frequency switching noise ($>300\text{ kHz}$) is largely rejected by the MCU ADC sample-and-hold circuit, the $10\text{k}\Omega / 10\text{k}\Omega$ divider and PCB trace capacitance form a natural low-pass filter.
- **BTL Offset Swings**: As the amplifier turns on or changes volume, the virtual ground bias can shift by up to $\pm 100\text{mV}$. Software dynamic DC estimation tracks and removes this drift.

### 2.3 Inter-Symbol Interference (ISI) & Codec Ringing
When tone frequencies are switched instantaneously, the A2DP decoder's synthesis filterbank rings for several milliseconds. If symbol duration is reduced below $60\text{ ms}$, the energy from symbol $N$ spills into the detection window of symbol $N+1$, causing packet errors.
- **Solution**: A conservative symbol duration ($120\text{ ms}$) combined with a $20\text{ ms}$ guard interval and 5 ms Hann windowing at symbol boundaries completely suppresses ISI.

### 2.4 Persistent Carrier Stream vs. Sleep Mode
A major discovery during hardware testing was the **A2DP auto-mute / sleep latency**:
- When audio playback stops, the host OS (Windows/Linux/Android) and the TWS earbud suspend the A2DP stream to save battery power.
- When new audio is played, the Bluetooth stack takes $200\text{ ms} - 500\text{ ms}$ to re-establish the A2DP audio pipe, resulting in clipped preamble tones.
- **Solution**: The transmitter transmits a persistent carrier tone ($1700\text{ Hz}$) before and between packet bursts, keeping the A2DP audio pipe continuously active and the AGC (Automatic Gain Control) stabilized.
