/*
  Demo 3: Energy Meter Magnet Tamper Alarm
  Sensor : BMM150 magnetometer (3-axis magnetic field)

  The board learns the normal field strength around the meter. A magnet brought
  close changes it. Three changed readings in a row raise the alarm.

  LED : BLUE = learning   GREEN = normal   RED = magnet detected
  Send n in Serial Monitor (115200 baud) to learn the normal field again.
*/
#include <Arduino_BMI270_BMM150.h>

const float LIMIT_UT = 30;              // change that means a magnet, microtesla

float normalField = 0;
int changedCount = 0, normalCount = 0;
bool tamper = false;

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

// Field strength from the three axes. Waits for a new reading.
float readField() {
  float x, y, z;
  while (!IMU.magneticFieldAvailable() || !IMU.readMagneticField(x, y, z)) delay(5);
  return sqrtf(x * x + y * y + z * z);
}

void learnNormal() {
  Serial.println("D03,change_uT=0,field_uT=0,limit=30,state=LEARNING");
  setColour(false, false, true);
  float sum = 0;
  for (int n = 0; n < 5; n++) readField();   // let the sensor settle
  for (int n = 0; n < 30; n++) sum += readField();
  normalField = sum / 30;
  tamper = false;
  changedCount = normalCount = 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  if (!IMU.begin()) sensorError("BMM150");
  delay(1000);
  learnNormal();
}

void loop() {
  if (Serial.read() == 'n') learnNormal();

  float field = readField();
  float change = fabsf(field - normalField);
  if (change > LIMIT_UT) { changedCount++; normalCount = 0; }
  else { normalCount++; changedCount = 0; }
  if (changedCount >= 3) tamper = true;
  if (normalCount >= 10) tamper = false;     // clears about 1 second later
  setColour(tamper, !tamper, false);

  Serial.print("D03,change_uT=");
  Serial.print(change, 1);
  Serial.print(",field_uT=");
  Serial.print(field, 1);
  Serial.print(",limit=30,state=");
  Serial.println(tamper ? "MAGNET" : "NORMAL");
}
