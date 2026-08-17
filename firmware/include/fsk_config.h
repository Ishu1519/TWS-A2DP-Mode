#ifndef FSK_CONFIG_H
#define FSK_CONFIG_H

#include <stdint.h>

// =============================================================================
// Physical Layer Parameters
// =============================================================================

#ifndef MODEM_ADC_PIN
#define MODEM_ADC_PIN 34
#endif

// Target sampling frequency in Hertz (ESP32 analogRead paced loop)
#define SAMPLING_RATE_HZ       5800.0f

// Goertzel evaluation block size (samples per window)
#define BLOCK_SIZE             256

// Proven 3-tone FSK tone allocations (in Hz)
#define FREQ_TONE_0            700.0f   // Symbol 0
#define FREQ_TONE_1            1100.0f  // Symbol 1
#define FREQ_TONE_2            1700.0f  // Symbol 2 (Carrier / Sync / Marker)

// Symbol definitions
#define SYMBOL_NONE           -1
#define SYMBOL_0               0
#define SYMBOL_1               1
#define SYMBOL_2               2

// Detection thresholds
#define MIN_ENERGY_THRESHOLD   1.5e6f   // Minimum Goertzel magnitude squared for signal present
#define DOMINANCE_RATIO        2.2f     // Minimum ratio of primary tone power vs second highest tone

// Timing / Symbol debouncing parameters
// Consecutive matching window blocks required to register a stable symbol transition
#define SYMBOL_MIN_BLOCKS      2
#define SYMBOL_MAX_TIMEOUT_MS  3000

#endif // FSK_CONFIG_H
