# Hardware Architecture & Wiring Guide

This document describes the electrical interface between a repurposed Bluetooth TWS (True Wireless Stereo) earbud audio output and a microcontroller ADC (Analog-to-Digital Converter).

---

## 1. Electrical Overview & Precautions

```
                     ┌──────────────────────────────────────────────┐
                     │           Repurposed TWS Earbud              │
                     │                                              │
                     │  [ Bluetooth SoC ] ──> [ Class-D / AB Amp ]  │
                     │                                 │    │       │
                     └─────────────────────────────────┼────┼───────┘
                                                       │    │
                                            SPK1 (+) ──┘    └─── SPK2 (-) [DO NOT CONNECT TO GND!]
                                               │
                                               │ (Audio AC + DC Bias)
                                               ▼
                                            ┌─────┐
                                            │ 10k │ R1 (Top)
                                            └─────┘
                                               │
                                               ├───────────────► MCU ADC Pin (e.g. ESP32 GPIO34)
                                               │
                                            ┌─────┐
                                            │ 10k │ R2 (Bottom)
                                            └─────┘
                                               │
                                               ▼
      TWS Battery/Module GND ──────────────────────────────────► MCU GND
```

---

## 2. Tested Wiring Configuration

| TWS Terminal | Resistor Network | MCU Connection | Function |
| :--- | :--- | :--- | :--- |
| **SPK1 (+)** | To top of 10k $\Omega$ ($R_1$) | — | Audio signal out from earbud amplifier |
| **Divider Node** | Between $R_1$ (10k) and $R_2$ (10k) | **GPIO34 (ADC1_CH6)** | Attenuated analog audio signal input |
| **Divider Bottom** | Bottom of 10k $\Omega$ ($R_2$) | **GND** | Ground reference for divider |
| **TWS GND / B-** | Direct wire | **MCU GND** | Common ground reference |
| **SPK2 (-)** | **LEAVE FLOATING / DISCONNECTED** | — | **DO NOT connect to MCU Ground!** |

---

## 3. Critical Engineering Warning: BTL (Bridge-Tied Load) Output

> [!WARNING]
> **Do NOT connect `SPK2 (-)` to MCU Ground!**
> 
> Almost all modern TWS earbud chipsets (Jerry/JL AC69xx, Bluetrum, Realtek, Qualcomm, BES) utilize a **Bridge-Tied Load (BTL)** output stage for their internal speaker amplifier.
> 
> - In a BTL topology, both `SPK1` and `SPK2` are active driven outputs swinging around an internal virtual ground (typically $V_{DD}/2 \approx 1.5\text{V} - 1.8\text{V}$).
> - Connecting `SPK2` directly to MCU Ground creates a dead short across the negative amplifier half-bridge to GND, causing excessive current draw, severe distortion, or permanent destruction of the earbud SoC.
> - **Correct Approach**: Connect only `SPK1` through the voltage divider, take single-ended readings relative to true battery/module `GND`, and subtract DC offset in software or AC coupling.

---

## 4. Voltage Levels and ADC Protection

- **Raw Speaker Output**:
  - Peak-to-peak voltage $V_{pp} \approx 0.8\text{V} - 1.6\text{V}$ riding on $\approx 1.65\text{V}$ DC bias.
- **After 1:2 Divider ($10\text{k}\Omega / 10\text{k}\Omega$)**:
  - Peak-to-peak voltage $V_{pp} \approx 0.4\text{V} - 0.8\text{V}$ riding on $\approx 0.82\text{V}$ DC bias.
  - Signal safely stays within the $0\text{V} - 1.8\text{V}$ linear window of standard 3.3V microcontroller ADCs (e.g. ESP32 with 11dB attenuation).
- **Software DC Tracking**:
  - The firmware employs a 1st-order IIR high-pass filter ($y[n] = 0.995 y[n-1] + 0.005 x[n]$) to dynamically estimate and subtract DC bias, eliminating the need for bulky DC-blocking capacitors on a prototype breadboard.

---

## 5. Teardown & Tap Points on Common TWS Earbuds

1. **Opening the Casing**: Use a fine hobby knife or tweezers to pop open the ultrasonic weld seam near the ear-tip stem.
2. **Identifying Speaker Pads**: Look for two copper pads labeled `SPK+` / `SPK-`, `L+` / `L-`, or two thin enamel wires leading to the dynamic driver capsule.
3. **Identifying Ground**: Probe the battery negative tab (`B-` or `BAT-`) or the outer ground ring of the charging pads.
4. **Soldering Leads**: Solder thin 30 AWG kynar/magnet wire to `SPK+` and `BAT-`. Strain-relieve with hot glue or UV conformal coating.
