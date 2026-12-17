// BinBright motor test: drive the stepper from the Serial Monitor
// Board: Medication Diary rev A (ESP32 DevKitC + TMC2209)
// Serial Monitor: 115200 baud, line ending "Newline"
//
// Commands (type, then Enter):
//   p 1600   send exactly 1600 step pulses (use this to count steps per turn)
//   r 2      turn 2 revolutions (uses STEPS_PER_REV)
//   r -1     turn 1 revolution backwards
//   s 1500   set microseconds between pulses (bigger = slower, start at 2000)
//   x        motor off (coils free, shaft turns by hand)

const int STEP_PIN = 4, DIR_PIN = 22, EN_PIN = 5;  // rev A board
long STEPS_PER_REV = 1600;   // MEASURE IT: some modules need 3200
unsigned long stepUs = 2000; // 2000 us per pulse = about 19 RPM at 1600/rev

void move(long pulses) {
  digitalWrite(DIR_PIN, pulses >= 0 ? HIGH : LOW);
  long n = labs(pulses);
  digitalWrite(EN_PIN, LOW);            // LOW = driver on
  delay(5);
  Serial.printf("Moving %ld pulses at %lu us...\n", pulses, stepUs);
  for (long i = 0; i < n; i++) {
    digitalWrite(STEP_PIN, HIGH); delayMicroseconds(5);
    digitalWrite(STEP_PIN, LOW);  delayMicroseconds(stepUs);
  }
  Serial.println("Done. Motor still holding. Type x to release.");
}

void setup() {
  Serial.begin(115200);
  pinMode(STEP_PIN, OUTPUT); pinMode(DIR_PIN, OUTPUT); pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);           // start with the motor off
  delay(500);
  Serial.println("\nBinBright motor test. Commands: p <pulses>, r <revs>, s <us>, x");
}

void loop() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
  char cmd = line.charAt(0);
  float val = line.substring(1).toFloat();
  if (cmd == 'p') move((long)val);
  else if (cmd == 'r') move((long)(val * STEPS_PER_REV));
  else if (cmd == 's' && val >= 200) { stepUs = val; Serial.printf("Pulse gap now %lu us\n", stepUs); }
  else if (cmd == 'x') { digitalWrite(EN_PIN, HIGH); Serial.println("Motor off"); }
  else Serial.println("Huh? Try: p 1600, r 1, s 2000, x");
}
