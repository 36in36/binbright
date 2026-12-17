// BinBright: turn the drum, read the air, report over Serial
#include <Wire.h>
#include <SensirionI2cScd4x.h>     // Library Manager: "Sensirion I2C SCD4x"

const int STEP_PIN = 4, DIR_PIN = 22, EN_PIN = 5;  // rev A board
const int SDA_PIN = 13, SCL_PIN = 14;  // breakout rows (32 is a driver pin)
const int FAN_PIN = 19;                // MOSFET module (26 is a driver pin)

const long STEPS_PER_REV = 1600;  // MEASURE IT: mark the shaft, count
const long TURN_STEPS = 2 * STEPS_PER_REV;  // 720 degrees (x gear ratio)
const unsigned long STEP_US = 2000;          // bigger = slower drum
const unsigned long TURN_EVERY_MS = 60000;   // 1 min to test; hours later
const unsigned long READ_EVERY_MS = 5000;    // SCD41 updates every 5 s
const uint16_t FAN_ON_PPM = 2000;

SensirionI2cScd4x scd41;
long stepsLeft = 0;
unsigned long lastTurn = 0, lastRead = 0, lastStep = 0;

void setup() {
  Serial.begin(115200);
  pinMode(STEP_PIN, OUTPUT); pinMode(DIR_PIN, OUTPUT);
  pinMode(EN_PIN, OUTPUT);   pinMode(FAN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);          // HIGH = motor off (coils free)
  Wire.begin(SDA_PIN, SCL_PIN);
  scd41.begin(Wire, SCD41_I2C_ADDR_62);
  scd41.stopPeriodicMeasurement();     // start from a clean state
  delay(500);                          // OK to wait here, setup runs once
  scd41.startPeriodicMeasurement();
  Serial.println("BinBright starting");
}

void loop() {
  unsigned long now = millis();

  // 1. Time to turn?  Start a 720 degree move.
  if (stepsLeft == 0 && now - lastTurn >= TURN_EVERY_MS) {
    lastTurn = now;
    stepsLeft = TURN_STEPS;
    digitalWrite(EN_PIN, LOW);         // LOW = motor on
    Serial.println("Turning drum 720 deg");
  }

  // 2. Moving?  Send one step pulse when it is due.
  if (stepsLeft > 0 && micros() - lastStep >= STEP_US) {
    lastStep = micros();
    digitalWrite(STEP_PIN, HIGH); delayMicroseconds(5);
    digitalWrite(STEP_PIN, LOW);
    if (--stepsLeft == 0) digitalWrite(EN_PIN, HIGH);  // done
  }

  // 3. Time to read the air?
  if (now - lastRead >= READ_EVERY_MS) {
    lastRead = now;
    bool ready = false;
    uint16_t co2; float tempC, rh;
    scd41.getDataReadyStatus(ready);
    if (ready && scd41.readMeasurement(co2, tempC, rh) == 0) {
      Serial.printf("CO2 %u ppm | %.1f C | %.0f %%RH\n", co2, tempC, rh);
      digitalWrite(FAN_PIN, co2 > FAN_ON_PPM ? HIGH : LOW);
    } else {
      Serial.println("No new SCD41 reading (check wiring)");
    }
  }
}
