/*
  Demo 9: Electrical Panel Overheating Alert
  Sensor : HS3003 temperature

  A loose joint or an overloaded panel gets hotter than normal. The board learns
  the normal temperature and watches the rise above it.
  The limits are small so that a warm finger can show the working. A real panel
  would need larger limits.

  If the HS3003 gives no valid reading, the board uses the temperature sensor
  inside the LPS22HB pressure chip instead, and reports which one is in use.

  LED : BLUE = learning   GREEN = normal   YELLOW = warning   RED = hot
  Send n in Serial Monitor (115200 baud) to learn the normal temperature again.
*/
#include <Arduino_HS300x.h>
#include <Wire.h>

const float WARNING_RISE = 1.0;         // degrees C above normal
const float HOT_RISE = 2.0;             // degrees C above normal
const byte LPS22HB = 0x5C;              // I2C address of the backup sensor

float normalTemp = 0;
bool useBackup = false;

// The RGB LED is active LOW: LOW = on, HIGH = off
void setColour(bool red, bool green, bool blue) {
  digitalWrite(LEDR, red ? LOW : HIGH);
  digitalWrite(LEDG, green ? LOW : HIGH);
  digitalWrite(LEDB, blue ? LOW : HIGH);
}

// Stop here and blink red if the sensor does not answer
void sensorError(const char *name) {
  while (true) {
    Serial.print("ERROR: sensor not found: ");
    Serial.println(name);
    setColour(true, false, false);
    delay(300);
    setColour(false, false, false);
    delay(700);
  }
}

byte readRegister(byte address) {
  Wire1.beginTransmission(LPS22HB);
  Wire1.write(address);
  Wire1.endTransmission(false);
  Wire1.requestFrom(LPS22HB, (size_t)1);
  return Wire1.read();
}

bool startBackup() {
  if (readRegister(0x0F) != 0xB1) return false;        // WHO_AM_I
  Wire1.beginTransmission(LPS22HB);
  Wire1.write(0x10);                                   // CTRL_REG1
  Wire1.write(0x2E);                                   // 10 readings a second
  Wire1.endTransmission();
  delay(300);
  return true;
}

float readTemperature() {
  if (useBackup) {
    int16_t value = readRegister(0x2B) | (readRegister(0x2C) << 8);
    return value / 100.0f;                             // 100 counts = 1 degree C
  }
  float value = HS300x.readTemperature();
  while (isnan(value)) value = HS300x.readTemperature();
  return value;
}

void report(float rise, float temperature, const char *state) {
  Serial.print("D09,rise_C=");
  Serial.print(rise, 2);
  Serial.print(",temperature_C=");
  Serial.print(temperature, 2);
  Serial.print(",limit=2,sensor=");
  Serial.print(useBackup ? "LPS22HB" : "HS3003");
  Serial.print(",state=");
  Serial.println(state);
}

void learnNormal() {
  setColour(false, false, true);
  float sum = 0;
  for (int n = 0; n < 10; n++) {
    float temperature = readTemperature();
    report(0, temperature, "LEARNING");
    sum += temperature;
    delay(500);
  }
  normalTemp = sum / 10;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  int tries = 0;
  while (!HS300x.begin() && ++tries < 5) delay(200);
  if (tries == 5) {
    useBackup = true;
    if (!startBackup()) sensorError("HS3003 and LPS22HB");
  }
  learnNormal();
}

void loop() {
  if (Serial.read() == 'n') learnNormal();

  float temperature = readTemperature();
  float rise = temperature - normalTemp;
  const char *state = "NORMAL";
  if (rise > WARNING_RISE) state = "WARNING";
  if (rise > HOT_RISE) state = "HOT";
  setColour(rise > WARNING_RISE, rise <= HOT_RISE, false);

  report(rise, temperature, state);
  delay(500);
}
