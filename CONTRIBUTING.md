# Contributing to TWS-A2DP-Modem

Thank you for your interest in contributing to the **TWS-A2DP-Modem** project!

This project explores acoustic/analog wireless data transfer by repurposing Bluetooth A2DP audio receivers (such as discarded TWS earbuds) into unidirectional telemetry and control modems for microcontrollers.

---

## Areas We Welcome Contributions In

1. **Porting to Other Microcontrollers**:
   - ARM Cortex-M (STM32, RP2040, SAMD21)
   - RISC-V (CH32V, ESP32-C3/C6)
   - AVR (ATmega328P / ATtiny with optimized assembly Goertzel / Zero-Crossing)

2. **DSP & Demodulator Optimizations**:
   - Adaptive thresholding for fluctuating volume levels.
   - Dual-tone multi-frequency (DTMF) or 4-FSK / 8-FSK testing on high-SNR channels.
   - Phase-continuous FSK (CPFSK) modulation to minimize spectral splatter.

3. **Transmitter Tooling & Cross-Platform Utilities**:
   - Web Audio API browser transmitter (HTML5/WebAudio) for sending data directly from mobile browsers.
   - Android / iOS companion transmitter apps.
   - CLI enhancements and clean audio device selection.

4. **Channel Characterization**:
   - Measuring frequency response and phase delay across various TWS chipsets (e.g., JL/Jerry, Bluetrum, Qualcomm, Realtek, Airoha).

---

## Development Guidelines

- **Code Style**:
  - Firmware: Standard C/C++11 or higher, strictly avoiding platform-specific blocking code inside DSP loops where possible. Clean, self-documenting comments for DSP calculations (sample rates, k-factors, windowing).
  - Python: Clean PEP 8 compliance, type annotations, and descriptive docstrings.
- **Testing & Verification**:
  - Include verification logs or test scripts for any new demodulator or framing algorithm.
  - Run the automated test suite in `pc/verify_suite.py` before submitting PRs.
- **No Robot-Specific Coupling**:
  - Keep the core modem protocol generic and agnostic of downstream actuator/sensor applications.

---

## Submitting Pull Requests

1. Fork the repository.
2. Create a feature branch (`git checkout -b feature/arm-cortex-port`).
3. Commit your changes with clear, concise commit messages.
4. Push to your branch and open a Pull Request with a clear description of your hardware setup, measurements, and verification results.
