// ==============================================================================
// Arduino Uno TWS-A2DP Modem Packet Receiver
// Demodulates 3-FSK, synchronizes frames, decodes 6-trit bytes, validates CRC-8-CCITT.
// ==============================================================================

const int ANALOG_PIN = A0;
const uint16_t N_SAMPLES = 160;

// Goertzel coefficients for Fs ≈ 9615.38 Hz
const float COEFF_700  = 1.79447f;
const float COEFF_1100 = 1.50482f;
const float COEFF_1700 = 0.88785f;

int16_t sample_buffer[N_SAMPLES];

// Symbol Demodulator State Machine
enum ModemState {
  STATE_IDLE,
  STATE_TONE,
  STATE_GAP
};

ModemState current_state = STATE_IDLE;

float accum_s0 = 0.0f;
float accum_s1 = 0.0f;
float accum_s2 = 0.0f;
uint8_t tone_blocks = 0;
uint8_t silence_blocks = 0;
uint8_t active_blocks = 0;

const uint8_t MIN_TONE_BLOCKS = 3;     // ~50 ms
const uint8_t TONE_CONFIRM_BLOCKS = 2; // ~33 ms
const uint8_t GAP_CONFIRM_BLOCKS = 2;  // ~33 ms

// Packet Framing State Machine
enum PacketState {
  PKT_SEARCH_SYNC,
  PKT_READ_LEN,
  PKT_READ_PAYLOAD,
  PKT_READ_CRC,
  PKT_READ_END_MARKER
};

PacketState packet_state = PKT_SEARCH_SYNC;

const uint8_t SYNC_LEN = 6;
const uint8_t SYNC_PATTERN[SYNC_LEN] = {2, 0, 1, 0, 1, 2};
uint8_t sync_shift_reg[SYNC_LEN];

const uint8_t MAX_PAYLOAD_LEN = 32;
uint8_t payload_buffer[MAX_PAYLOAD_LEN + 1];
uint8_t expected_len = 0;
uint8_t bytes_received = 0;
uint8_t expected_crc = 0;

uint8_t trit_buffer[6];
uint8_t trit_count = 0;

unsigned long last_symbol_time = 0;
const unsigned long PACKET_TIMEOUT_MS = 2000;

float compute_goertzel(const int16_t* samples, uint16_t n, float coeff) {
  float s_prev = 0.0f;
  float s_prev2 = 0.0f;
  for (uint16_t i = 0; i < n; i++) {
    float s = (float)samples[i] + coeff * s_prev - s_prev2;
    s_prev2 = s_prev;
    s_prev = s;
  }
  float power = s_prev * s_prev + s_prev2 * s_prev2 - coeff * s_prev * s_prev2;
  return (power > 0.0f) ? power : 0.0f;
}

uint8_t trits_to_byte(const uint8_t* trits) {
  uint8_t hi = trits[0] * 9 + trits[1] * 3 + trits[2];
  uint8_t lo = trits[3] * 9 + trits[4] * 3 + trits[5];
  return ((hi & 0x0F) << 4) | (lo & 0x0F);
}

uint8_t crc8_ccitt(const uint8_t *data, uint8_t len) {
  uint8_t crc = 0x00;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t j = 0; j < 8; j++) {
      if (crc & 0x80) {
        crc = (crc << 1) ^ 0x07;
      } else {
        crc = (crc << 1);
      }
    }
  }
  return crc;
}

void reset_packet_receiver() {
  packet_state = PKT_SEARCH_SYNC;
  trit_count = 0;
  bytes_received = 0;
  expected_len = 0;
  for (uint8_t i = 0; i < SYNC_LEN; i++) {
    sync_shift_reg[i] = 255;
  }
}

void process_symbol(uint8_t sym) {
  last_symbol_time = millis();
  
  switch (packet_state) {
    case PKT_SEARCH_SYNC:
      // Slide incoming symbol into shift register
      for (uint8_t i = 0; i < SYNC_LEN - 1; i++) {
        sync_shift_reg[i] = sync_shift_reg[i + 1];
      }
      sync_shift_reg[SYNC_LEN - 1] = sym;
      
      // Check for sync pattern match
      {
        bool match = true;
        for (uint8_t i = 0; i < SYNC_LEN; i++) {
          if (sync_shift_reg[i] != SYNC_PATTERN[i]) {
            match = false;
            break;
          }
        }
        if (match) {
          Serial.println(F("PACKET_START"));
          packet_state = PKT_READ_LEN;
          trit_count = 0;
        }
      }
      break;
      
    case PKT_READ_LEN:
      trit_buffer[trit_count++] = sym;
      if (trit_count == 6) {
        expected_len = trits_to_byte(trit_buffer);
        trit_count = 0;
        bytes_received = 0;
        if (expected_len == 0 || expected_len > MAX_PAYLOAD_LEN) {
          Serial.println(F("PACKET_ERROR: INVALID_LEN"));
          reset_packet_receiver();
        } else {
          packet_state = PKT_READ_PAYLOAD;
        }
      }
      break;
      
    case PKT_READ_PAYLOAD:
      trit_buffer[trit_count++] = sym;
      if (trit_count == 6) {
        payload_buffer[bytes_received++] = trits_to_byte(trit_buffer);
        trit_count = 0;
        if (bytes_received == expected_len) {
          payload_buffer[bytes_received] = '\0'; // Null-terminate string
          packet_state = PKT_READ_CRC;
        }
      }
      break;
      
    case PKT_READ_CRC:
      trit_buffer[trit_count++] = sym;
      if (trit_count == 6) {
        expected_crc = trits_to_byte(trit_buffer);
        trit_count = 0;
        packet_state = PKT_READ_END_MARKER;
      }
      break;
      
    case PKT_READ_END_MARKER:
      if (sym == 2) {
        uint8_t calc_crc = crc8_ccitt(payload_buffer, expected_len);
        Serial.print(F("PAYLOAD="));
        for (uint8_t i = 0; i < expected_len; i++) {
          Serial.write(payload_buffer[i]);
        }
        Serial.println();
        
        if (calc_crc == expected_crc) {
          Serial.println(F("CRC=OK"));
          Serial.println(F("PACKET_OK"));
        } else {
          Serial.print(F("CRC=FAIL (calc: 0x"));
          Serial.print(calc_crc, HEX);
          Serial.print(F(", exp: 0x"));
          Serial.print(expected_crc, HEX);
          Serial.println(F(")"));
        }
      } else {
        Serial.println(F("PACKET_ERROR: BAD_END_MARKER"));
      }
      reset_packet_receiver();
      break;
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000);
  
  pinMode(ANALOG_PIN, INPUT);
  reset_packet_receiver();
  
  Serial.println(F("\n--- Arduino Uno TWS Packet Modem Receiver ---"));
  Serial.println(F("Waiting for packets (180ms tone / 140ms gap)..."));
  delay(100);
}

void loop() {
  // Check packet timeout
  if (packet_state != PKT_SEARCH_SYNC && (millis() - last_symbol_time > PACKET_TIMEOUT_MS)) {
    Serial.println(F("PACKET_TIMEOUT"));
    reset_packet_receiver();
  }
  
  uint16_t min_val = 1023;
  uint16_t max_val = 0;
  uint32_t sum = 0;
  
  for (uint16_t i = 0; i < N_SAMPLES; i++) {
    uint16_t raw = analogRead(ANALOG_PIN);
    sample_buffer[i] = (int16_t)raw;
    if (raw < min_val) min_val = raw;
    if (raw > max_val) max_val = raw;
    sum += raw;
  }
  
  uint16_t vpp = (max_val >= min_val) ? (max_val - min_val) : 0;
  int16_t avg = (int16_t)(sum / N_SAMPLES);
  
  // Center samples
  for (uint16_t i = 0; i < N_SAMPLES; i++) {
    sample_buffer[i] -= avg;
  }
  
  // Compute Goertzel powers
  float p0 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_700);
  float p1 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_1100);
  float p2 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_1700);
  float p_total = p0 + p1 + p2;
  
  bool is_tone = false;
  float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;
  
  if (vpp >= 20 && p_total > 1000.0f) {
    s0 = p0 / p_total;
    s1 = p1 / p_total;
    s2 = p2 / p_total;
    if (s0 > 0.50f || s1 > 0.50f || s2 > 0.50f) {
      is_tone = true;
    }
  }
  
  // State Machine for Symbol Timing and Synchronization
  switch (current_state) {
    case STATE_IDLE:
      if (is_tone) {
        active_blocks++;
        if (active_blocks >= TONE_CONFIRM_BLOCKS) {
          current_state = STATE_TONE;
          tone_blocks = active_blocks;
          accum_s0 = s0 * active_blocks;
          accum_s1 = s1 * active_blocks;
          accum_s2 = s2 * active_blocks;
          silence_blocks = 0;
        }
      } else {
        active_blocks = 0;
      }
      break;
      
    case STATE_TONE:
      if (is_tone) {
        tone_blocks++;
        accum_s0 += s0;
        accum_s1 += s1;
        accum_s2 += s2;
        silence_blocks = 0;
      } else {
        silence_blocks++;
        if (silence_blocks >= GAP_CONFIRM_BLOCKS) {
          // Tone has concluded -> emit symbol to packet layer
          if (tone_blocks >= MIN_TONE_BLOCKS) {
            int decoded_sym = -1;
            if (accum_s0 > accum_s1 && accum_s0 > accum_s2) {
              decoded_sym = 0;
            } else if (accum_s1 > accum_s0 && accum_s1 > accum_s2) {
              decoded_sym = 1;
            } else if (accum_s2 > accum_s0 && accum_s2 > accum_s1) {
              decoded_sym = 2;
            }
            
            if (decoded_sym >= 0) {
              process_symbol((uint8_t)decoded_sym);
            }
          }
          current_state = STATE_GAP;
          active_blocks = 0;
          silence_blocks = 0;
        }
      }
      break;
      
    case STATE_GAP:
      if (is_tone) {
        active_blocks++;
        if (active_blocks >= TONE_CONFIRM_BLOCKS) {
          current_state = STATE_TONE;
          tone_blocks = active_blocks;
          accum_s0 = s0 * active_blocks;
          accum_s1 = s1 * active_blocks;
          accum_s2 = s2 * active_blocks;
          silence_blocks = 0;
        }
      } else {
        active_blocks = 0;
        silence_blocks++;
        if (silence_blocks > 20) { // ~330 ms silence
          current_state = STATE_IDLE;
        }
      }
      break;
  }
}
