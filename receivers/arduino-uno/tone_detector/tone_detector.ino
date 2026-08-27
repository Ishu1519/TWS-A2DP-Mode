// ==============================================================================
// Arduino Uno 3-Frequency FSK Detector for TWS-A2DP Modem
// Measures relative power across 700 Hz (0), 1100 Hz (1), and 1700 Hz (2)
// ==============================================================================

const int ANALOG_PIN = A0;
const uint16_t N_SAMPLES = 160;

// Goertzel coefficients for Fs ≈ 9615.38 Hz
// Coeff = 2 * cos(2 * pi * f / Fs)
const float COEFF_700  = 1.79447f;
const float COEFF_1100 = 1.50482f;
const float COEFF_1700 = 0.88785f;

int16_t sample_buffer[N_SAMPLES];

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
  
  Serial.println(F("\n--- Arduino Uno 3-Tone FSK Detector ---"));
  Serial.println(F("Format: SYM | S0(700) | S1(1100) | S2(1700) | VPP | Fs"));
  delay(100);
}

void loop() {
  uint16_t min_val = 1023;
  uint16_t max_val = 0;
  uint32_t sum = 0;
  
  unsigned long start_micros = micros();
  
  for (uint16_t i = 0; i < N_SAMPLES; i++) {
    uint16_t raw = analogRead(ANALOG_PIN);
    sample_buffer[i] = (int16_t)raw;
    if (raw < min_val) min_val = raw;
    if (raw > max_val) max_val = raw;
    sum += raw;
  }
  
  unsigned long elapsed = micros() - start_micros;
  float fs = (elapsed > 0) ? ((float)N_SAMPLES * 1000000.0f / (float)elapsed) : 0.0f;
  
  uint16_t vpp = (max_val >= min_val) ? (max_val - min_val) : 0;
  int16_t avg = (int16_t)(sum / N_SAMPLES);
  
  // Center samples around 0 (remove DC bias)
  for (uint16_t i = 0; i < N_SAMPLES; i++) {
    sample_buffer[i] -= avg;
  }
  
  // Calculate Goertzel powers
  float p0 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_700);
  float p1 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_1100);
  float p2 = compute_goertzel(sample_buffer, N_SAMPLES, COEFF_1700);
  float p_total = p0 + p1 + p2;
  
  float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;
  int detected_symbol = -1; // -1 = SILENCE / IDLE
  
  if (vpp >= 20 && p_total > 1000.0f) {
    s0 = p0 / p_total;
    s1 = p1 / p_total;
    s2 = p2 / p_total;
    
    // Check dominant tone (> 50% relative power)
    if (s0 > s1 && s0 > s2 && s0 > 0.50f) {
      detected_symbol = 0;
    } else if (s1 > s0 && s1 > s2 && s1 > 0.50f) {
      detected_symbol = 1;
    } else if (s2 > s0 && s2 > s1 && s2 > 0.50f) {
      detected_symbol = 2;
    }
  }
  
  // Print results
  if (detected_symbol >= 0) {
    Serial.print(F("SYM: "));
    Serial.print(detected_symbol);
  } else {
    Serial.print(F("SYM: IDLE"));
  }
  
  Serial.print(F(" | S0: "));
  Serial.print(s0, 3);
  Serial.print(F(" | S1: "));
  Serial.print(s1, 3);
  Serial.print(F(" | S2: "));
  Serial.print(s2, 3);
  Serial.print(F(" | VPP: "));
  Serial.print(vpp);
  Serial.print(F(" | Fs: "));
  Serial.print(fs, 1);
  Serial.println(F(" Hz"));
  
  delay(50);
}
