// ==============================================================================
// Arduino Uno 3-FSK Symbol Timing & Synchronization
// Target frequencies: 700 Hz (0), 1100 Hz (1), 1700 Hz (2)
// Symbol Timing: 180 ms tone, 140 ms gap (320 ms symbol period)
// ==============================================================================

const int ANALOG_PIN = A0;
const uint16_t N_SAMPLES = 160;

// Goertzel coefficients for Fs ≈ 9615.38 Hz
const float COEFF_700  = 1.79447f;
const float COEFF_1100 = 1.50482f;
const float COEFF_1700 = 0.88785f;

int16_t sample_buffer[N_SAMPLES];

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

const uint8_t MIN_TONE_BLOCKS = 3;     // ~50 ms minimum valid tone duration
const uint8_t TONE_CONFIRM_BLOCKS = 2; // ~33 ms tone onset confirmation
const uint8_t GAP_CONFIRM_BLOCKS = 2;  // ~33 ms silence/gap confirmation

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

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000);
  
  pinMode(ANALOG_PIN, INPUT);
  
  Serial.println(F("\n--- Arduino Uno 3-FSK Symbol Synchronizer ---"));
  Serial.println(F("Ready for symbol stream (180ms tone / 140ms gap)"));
  delay(100);
}

void loop() {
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
  
  // Center samples (remove DC bias)
  for (uint16_t i = 0; i < N_SAMPLES; i++) {
    sample_buffer[i] -= avg;
  }
  
  // Calculate Goertzel powers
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
          // Tone has concluded -> emit symbol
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
              Serial.print(F("SYM:"));
              Serial.println(decoded_sym);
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
        if (silence_blocks > 20) { // ~330 ms of silence returns state machine to IDLE
          current_state = STATE_IDLE;
        }
      }
      break;
  }
}
