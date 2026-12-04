// Test 4: Sound sensor module (microphone) - noise level
// Wiring: AO -> UNO A1, + -> 5V, G -> GND  (DO is not used)
// A microphone signal is a wave, so a single reading means little.
// Instead we sample for 50 ms and measure the difference between the
// highest and lowest value (peak-to-peak) = how loud it is.

#define SOUND_PIN A1
#define SAMPLE_WINDOW 50  // milliseconds

void setup() {
  Serial.begin(9600);
  Serial.println("Sound sensor test started");
}

void loop() {
  unsigned long start = millis();
  int minValue = 1023;
  int maxValue = 0;

  while (millis() - start < SAMPLE_WINDOW) {
    int sample = analogRead(SOUND_PIN);
    if (sample > maxValue) maxValue = sample;
    if (sample < minValue) minValue = sample;
  }

  int noise = maxValue - minValue;  // 0 = silent, bigger = louder

  Serial.print("Noise level: ");
  Serial.print(noise);

  // measured: silence = 1-2, talking/clap = 80-270
  if (noise > 20) {
    Serial.println("  -> LOUD");
  } else {
    Serial.println("  -> quiet");
  }

  delay(200);
}
