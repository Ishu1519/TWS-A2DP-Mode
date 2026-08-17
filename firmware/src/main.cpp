/**
 * @file main.cpp
 * @brief TWS-A2DP-Modem: Reference Microcontroller Receiver Firmware (ESP32)
 * 
 * Demodulates 3-tone FSK audio signals received from the analog speaker output
 * of a Bluetooth A2DP receiver (e.g. repurposed TWS earbud) into framed data packets.
 * 
 * Hardware Signal Chain:
 * PC/Phone -> BT A2DP -> TWS SPK1 -> 10k/10k Divider -> ESP32 GPIO34 (ADC1_CH6)
 * 
 * Demodulator Architecture:
 * - Sampling: Paced ADC at ~5.8 kHz (172 us per sample)
 * - Tone Filters: Fixed Goertzel Filter Bank (700 Hz, 1100 Hz, 1700 Hz)
 * - Preamble Tracker: Detects 6-trit sync marker [2, 0, 1, 0, 1, 2]
 * - Symbol Clock: Locks symbol boundaries upon sync detection
 * - CRC-8 CCITT validation
 */

#include <Arduino.h>
#include <math.h>
#include "fsk_config.h"
#include "crc8.h"
#include "packet.h"

// =============================================================================
// Goertzel Filter Bank Definitions
// =============================================================================

struct GoertzelFilter {
    float targetFreq;
    float coeff;
    float s_prev;
    float s_prev2;
    float power;
};

static GoertzelFilter filters[3];

static void init_goertzel_filters() {
    float freqs[3] = { FREQ_TONE_0, FREQ_TONE_1, FREQ_TONE_2 };
    for (int i = 0; i < 3; i++) {
        filters[i].targetFreq = freqs[i];
        float k = roundf((BLOCK_SIZE * freqs[i]) / SAMPLING_RATE_HZ);
        float omega = (2.0f * M_PI * k) / BLOCK_SIZE;
        filters[i].coeff = 2.0f * cosf(omega);
        filters[i].s_prev = 0.0f;
        filters[i].s_prev2 = 0.0f;
        filters[i].power = 0.0f;
    }
}

static inline void goertzel_reset() {
    for (int i = 0; i < 3; i++) {
        filters[i].s_prev = 0.0f;
        filters[i].s_prev2 = 0.0f;
        filters[i].power = 0.0f;
    }
}

static inline void goertzel_process_sample(float sample) {
    for (int i = 0; i < 3; i++) {
        float s = sample + filters[i].coeff * filters[i].s_prev - filters[i].s_prev2;
        filters[i].s_prev2 = filters[i].s_prev;
        filters[i].s_prev = s;
    }
}

static inline void goertzel_compute_powers() {
    for (int i = 0; i < 3; i++) {
        filters[i].power = filters[i].s_prev2 * filters[i].s_prev2 +
                           filters[i].s_prev * filters[i].s_prev -
                           filters[i].coeff * filters[i].s_prev * filters[i].s_prev2;
    }
}

static int get_dominant_tone() {
    float p0 = filters[0].power;
    float p1 = filters[1].power;
    float p2 = filters[2].power;

    float max_p = p0;
    int best_sym = SYMBOL_0;
    float second_p = 0.0f;

    if (p1 > max_p) {
        second_p = max_p;
        max_p = p1;
        best_sym = SYMBOL_1;
    } else {
        second_p = p1;
    }

    if (p2 > max_p) {
        second_p = max_p;
        max_p = p2;
        best_sym = SYMBOL_2;
    } else if (p2 > second_p) {
        second_p = p2;
    }

    if (max_p < MIN_ENERGY_THRESHOLD) {
        return SYMBOL_NONE;
    }

    if (second_p > 0.001f && (max_p / second_p) < DOMINANCE_RATIO) {
        return SYMBOL_NONE; // Ambiguous / transition period
    }

    return best_sym;
}

// =============================================================================
// Protocol Framing & State Machine
// =============================================================================

static const uint8_t SYNC_PATTERN[6] = { SYMBOL_2, SYMBOL_0, SYMBOL_1, SYMBOL_0, SYMBOL_1, SYMBOL_2 };
static uint8_t syncHistory[6] = { 0 };

static ModemRxState rxState = STATE_IDLE_CARRIER;
static ModemPacket currentPacket;
static uint8_t tritBuffer[6];
static uint8_t tritCount = 0;
static uint8_t payloadBytesRead = 0;
static uint32_t lastSymbolTimeMs = 0;
static uint32_t packetsReceivedTotal = 0;
static uint32_t packetsCrcPassed = 0;

static void reset_rx_state() {
    rxState = STATE_IDLE_CARRIER;
    tritCount = 0;
    payloadBytesRead = 0;
    memset(syncHistory, 0xFF, sizeof(syncHistory));
    memset(&currentPacket, 0, sizeof(currentPacket));
}

static void dispatch_command(const char *cmd, size_t len) {
    char buf[MAX_PAYLOAD_SIZE + 1];
    if (len > MAX_PAYLOAD_SIZE) len = MAX_PAYLOAD_SIZE;
    memcpy(buf, cmd, len);
    buf[len] = '\0';

    Serial.print("[COMMAND EXEC] Received command: \"");
    Serial.print(buf);
    Serial.println("\"");

    // Generic protocol demonstrations (not tied to any specific robot)
    if (strcmp(buf, "HELLO") == 0) {
        Serial.println("  -> [RESP] HELLO_ACK: TWS Modem Ready");
    } else if (strcmp(buf, "PING") == 0) {
        Serial.println("  -> [RESP] PONG");
    } else if (strcmp(buf, "STATUS?") == 0) {
        Serial.printf("  -> [RESP] STAT: PKT_TOTAL=%u PKT_OK=%u PER=%.1f%%\n",
                      packetsReceivedTotal, packetsCrcPassed,
                      packetsReceivedTotal ? 100.0f * (1.0f - (float)packetsCrcPassed / packetsReceivedTotal) : 0.0f);
    } else if (strncmp(buf, "RELAY=", 6) == 0) {
        int val = atoi(buf + 6);
        Serial.printf("  -> [ACTION] Set generic relay state to %d\n", val);
    } else if (strncmp(buf, "MOTOR=", 6) == 0) {
        int val = atoi(buf + 6);
        Serial.printf("  -> [ACTION] Set generic motor channel value to %d\n", val);
    } else {
        Serial.println("  -> [RESP] GENERIC_DATA_ACK");
    }
}

static void process_clocked_symbol(int sym) {
    lastSymbolTimeMs = millis();

    switch (rxState) {
        case STATE_IDLE_CARRIER:
            // Shift history
            for (int i = 0; i < 5; i++) {
                syncHistory[i] = syncHistory[i + 1];
            }
            syncHistory[5] = (uint8_t)sym;

            if (memcmp(syncHistory, SYNC_PATTERN, 6) == 0) {
                rxState = STATE_READ_LENGTH;
                tritCount = 0;
                payloadBytesRead = 0;
                memset(syncHistory, 0xFF, sizeof(syncHistory));
                Serial.println("\n[MODEM RX] Preamble sync locked. Decoding length...");
            }
            break;

        case STATE_READ_LENGTH:
            tritBuffer[tritCount++] = (uint8_t)sym;
            if (tritCount == 6) {
                uint8_t hi = trits_to_nibble(tritBuffer[0], tritBuffer[1], tritBuffer[2]);
                uint8_t lo = trits_to_nibble(tritBuffer[3], tritBuffer[4], tritBuffer[5]);
                currentPacket.length = (hi << 4) | (lo & 0x0F);
                tritCount = 0;
                payloadBytesRead = 0;

                if (currentPacket.length == 0 || currentPacket.length > MAX_PAYLOAD_SIZE) {
                    Serial.printf("[MODEM RX] Invalid length (%u). Aborting.\n", currentPacket.length);
                    reset_rx_state();
                } else {
                    Serial.printf("[MODEM RX] Payload length: %u bytes. Decoding payload...\n", currentPacket.length);
                    rxState = STATE_READ_PAYLOAD;
                }
            }
            break;

        case STATE_READ_PAYLOAD:
            tritBuffer[tritCount++] = (uint8_t)sym;
            if (tritCount == 6) {
                uint8_t hi = trits_to_nibble(tritBuffer[0], tritBuffer[1], tritBuffer[2]);
                uint8_t lo = trits_to_nibble(tritBuffer[3], tritBuffer[4], tritBuffer[5]);
                currentPacket.payload[payloadBytesRead++] = (hi << 4) | (lo & 0x0F);
                tritCount = 0;

                if (payloadBytesRead >= currentPacket.length) {
                    rxState = STATE_READ_CRC;
                    Serial.println("[MODEM RX] Payload complete. Reading CRC-8...");
                }
            }
            break;

        case STATE_READ_CRC:
            tritBuffer[tritCount++] = (uint8_t)sym;
            if (tritCount == 6) {
                uint8_t hi = trits_to_nibble(tritBuffer[0], tritBuffer[1], tritBuffer[2]);
                uint8_t lo = trits_to_nibble(tritBuffer[3], tritBuffer[4], tritBuffer[5]);
                currentPacket.crc8 = (hi << 4) | (lo & 0x0F);
                tritCount = 0;
                rxState = STATE_VERIFY_END;
            }
            break;

        case STATE_VERIFY_END:
            if (sym == SYMBOL_2) {
                packetsReceivedTotal++;
                uint8_t calcCrc = crc8_calculate(currentPacket.payload, currentPacket.length);
                if (calcCrc == currentPacket.crc8) {
                    packetsCrcPassed++;
                    currentPacket.valid = true;
                    Serial.printf("[MODEM RX] [SUCCESS] Packet #%u CRC Match (0x%02X). Length=%u\n",
                                  packetsReceivedTotal, currentPacket.crc8, currentPacket.length);
                    dispatch_command((const char *)currentPacket.payload, currentPacket.length);
                } else {
                    Serial.printf("[MODEM RX] [CRC ERROR] Packet #%u CRC mismatch! Expected=0x%02X, Calc=0x%02X\n",
                                  packetsReceivedTotal, currentPacket.crc8, calcCrc);
                }
                reset_rx_state();
            } else {
                Serial.println("[MODEM RX] Missing end delimiter. Frame dropped.");
                reset_rx_state();
            }
            break;
    }
}

// =============================================================================
// Sampling & Main Execution Loop
// =============================================================================

static float ringBuffer[BLOCK_SIZE];
static int ringIdx = 0;
static float dcEstimate = 2048.0f;
static int sampleIntervalCounter = 0;

// Number of ADC samples per symbol slot (140 ms @ 5800 Hz = 812 samples)
#define SAMPLES_PER_SYMBOL     812

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println("=================================================");
    Serial.println("   TWS-A2DP-Modem : Reference ESP32 Receiver");
    Serial.println("   Sampling: ~5.8 kHz | Tones: 700/1100/1700 Hz");
    Serial.println("   Symbol Duration: 140 ms | Modulation: 3-FSK");
    Serial.println("=================================================");

    analogReadResolution(12);
    analogSetPinAttenuation(MODEM_ADC_PIN, ADC_11db);
    pinMode(MODEM_ADC_PIN, INPUT);

    init_goertzel_filters();
    reset_rx_state();
}

void loop() {
    static uint32_t nextSampleUs = 0;
    uint32_t nowUs = micros();

    if (nowUs >= nextSampleUs) {
        nextSampleUs = nowUs + 172; // ~5814 Hz

        int rawAdc = analogRead(MODEM_ADC_PIN);
        dcEstimate = 0.995f * dcEstimate + 0.005f * (float)rawAdc;
        float sample = (float)rawAdc - dcEstimate;

        ringBuffer[ringIdx] = sample;
        ringIdx = (ringIdx + 1) % BLOCK_SIZE;

        sampleIntervalCounter++;

        // In IDLE hunt mode: check every 256 samples (sliding search)
        // In SYNC LOCKED mode: check once every symbol interval (812 samples)
        int triggerSamples = (rxState == STATE_IDLE_CARRIER) ? 256 : SAMPLES_PER_SYMBOL;

        if (sampleIntervalCounter >= triggerSamples) {
            sampleIntervalCounter = 0;

            // Run Goertzel over current 256 sample window
            goertzel_reset();
            int idx = ringIdx;
            for (int i = 0; i < BLOCK_SIZE; i++) {
                goertzel_process_sample(ringBuffer[idx]);
                idx = (idx + 1) % BLOCK_SIZE;
            }
            goertzel_compute_powers();

            int sym = get_dominant_tone();
            if (sym != SYMBOL_NONE) {
                process_clocked_symbol(sym);
            }
        }
    }

    if (rxState != STATE_IDLE_CARRIER && (millis() - lastSymbolTimeMs > SYMBOL_MAX_TIMEOUT_MS)) {
        Serial.println("[MODEM RX] Receiver timeout expired. Resetting to IDLE.");
        reset_rx_state();
    }
}
