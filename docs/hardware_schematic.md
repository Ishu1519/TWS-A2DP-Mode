# Hardware Schematic & Wiring Guide

This document describes the physical interface between the repurposed TWS earbud and the target microcontroller (ESP32 reference receiver and Arduino Uno non-Bluetooth receiver).

---

## 1. Overall System Wiring Diagram

```
+-------------------------------------------------------------------------+
|                               TWS EARBUD                                |
|                                                                         |
|  [ Bluetooth SoC ] ---> [ Internal Amp ] ---> SPK1 (Positive Output)    |
|                                         ---> SPK2 (BTL Inverted Output)|
|  [ Battery / GND ] -------------------------> GND  (Earbud Ground)      |
+-------------------------------------------------------------------------+
                                 |         |        |
                  SPK1 (Audio)   |         |        |  GND (Ground)
                  +--------------+         |        +--------------+
                  |                        |                       |
                  v                        v (DO NOT CONNECT)      v
        +-------------------+           [FLOAT]           +----------------+
        | Microcontroller   |                             | MCU Ground     |
        | ADC Pin:          |                             | (ESP32 / Uno)  |
        | - ESP32: Pin 34   |                             +-------+--------+
        | - Uno:   Pin A0   |                                     |
        +---------+---------+                                     |
                  |                                               |
                  +-----------[ 10kΩ Resistor ]-------------------+
```

---

## 2. Pin Connections

### Arduino Uno (8-Bit Non-Bluetooth Receiver)

| Earbud Terminal | Arduino Uno Pin | Purpose | Notes |
| :--- | :--- | :--- | :--- |
| **SPK1** | **Pin A0** | Analog Signal Input | Connected to ATmega328P 10-bit ADC channel 0. |
| **GND** | **GND** | Common Signal Ground | References earbud audio output to Arduino ground. |
| **SPK2** | **NC (No Connect)** | **MUST BE FLOATING** | **Never connect to GND (BTL output driver).** |
| — | **A0 to GND** | 10kΩ Pulldown Resistor | Prevents floating ADC readings during audio silence. |

### ESP32 Dev Module (32-Bit Reference Platform)

| Earbud Terminal | ESP32 Pin | Purpose | Notes |
| :--- | :--- | :--- | :--- |
| **SPK1** | **GPIO 34 (ADC1_CH6)** | Analog Signal Input | Input-only pin with 12-bit SAR ADC. |
| **GND** | **GND** | Common Ground | References earbud audio to ESP32 ground. |
| **SPK2** | **NC (No Connect)** | **MUST BE FLOATING** | **Never connect to GND.** |
| — | **GPIO 34 to GND** | 10kΩ Pulldown Resistor | Prevents floating ADC pin when audio amplifier turns off. |

---

## 3. Critical Safety Warning: Bridge-Tied Load (BTL) Outputs

> [!CAUTION]
> **DO NOT CONNECT SPK2 TO GROUND!**
> 
> Earbud audio amplifiers use a **Bridge-Tied Load (BTL)** topology to double the voltage swing from single-cell lithium batteries (3.7V). In a BTL circuit:
> - **SPK1** is driven by a non-inverting power amplifier.
> - **SPK2** is driven by an inverting power amplifier with opposite phase.
> - **Neither speaker wire is connected to battery ground.**
>
> If you connect SPK2 to MCU GND, you will create a dead short between the active low-side amplifier output and system ground. This causes excessive current draw, signal clipping, and potential damage to the earbud amplifier.
>
> **Correct connection:**
> 1. Solder a lead to **SPK1** (or the positive speaker pad).
> 2. Solder a lead to the earbud's **Battery GND / Charging Ground pad**.
> 3. Leave **SPK2 completely disconnected / floating**.

---

## 4. Passive Component Selection

- **Pulldown Resistor (10kΩ, 1/4W)**:
  - When the Bluetooth A2DP audio stream is idle, earbud DACs enter power-saving high-impedance mode.
  - The 10kΩ resistor drains residual charge and pulls the ADC pin cleanly to 0V ($V_{pp} \le 2$ counts), preventing floating noise from triggering false Goertzel detections.
