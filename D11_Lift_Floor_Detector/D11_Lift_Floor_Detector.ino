/*
  Demo 11: Lift Floor-Change Detector
  Sensor : LPS22HB barometric pressure

  Air pressure falls by about 0.12 hPa for each metre climbed. The board learns
  the pressure on the starting floor, turns the change into height, and counts
  floors. No extra library is needed: the sensor is read directly over I2C.

  LED : BLUE = learning   GREEN = same floor   YELLOW = above   RED = below
  Send n in Serial Monitor (115200 baud) to make this the starting floor.
*/
#include <Wire.h>

const byte SENSOR = 0x5C;               // I2C address of the LPS22HB
const float FLOOR_M = 3.0;              // height of one floor
const float CHANGE_M = 2.0;             // move this far to count a new floor
const float WEATHER_SHARE = 0.001;      // slow correction, 10 times a second

float startPressure = 0, height = 0;
float weather = 0;                      // false height caused by weather, in m
int floorNumber = 0;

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
  Wire1.beginTransmission(SENSOR);
  Wire1.write(address);
  Wire1.endTransmission(false);
  Wire1.requestFrom(SENSOR, (size_t)1);
  return Wire1.read();
}

// Wait for a new reading and return it in hPa
float readPressure() {
  while (!(readRegister(0x27) & 1)) delay(5);          // STATUS: new pressure ready
  long value = readRegister(0x28);                     // lowest byte
  value |= (long)readRegister(0x29) << 8;
  value |= (long)readRegister(0x2A) << 16;             // highest byte
  return value / 4096.0f;                              // 4096 counts = 1 hPa
}

void learnFloor() {
  Serial.println("D11,height_m=0,pressure_hPa=0,floor=0,state=LEARNING");
  setColour(false, false, true);
  for (int n = 0; n < 20; n++) readPressure();         // let the filter settle
  float sum = 0;
  for (int n = 0; n < 30; n++) sum += readPressure();
  startPressure = sum / 30;
  height = weather = 0;
  floorNumber = 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  Wire1.begin();                                       // the onboard sensor bus
  if (readRegister(0x0F) != 0xB1) sensorError("LPS22HB");   // WHO_AM_I
  Wire1.beginTransmission(SENSOR);
  Wire1.write(0x10);                                   // CTRL_REG1
  Wire1.write(0x2E);                                   // 10 Hz, strongest filter
  Wire1.endTransmission();
  learnFloor();
}

void loop() {
  if (Serial.read() == 'n') learnFloor();

  float pressure = readPressure();
  float newHeight = 44330 * (1 - powf(pressure / startPressure, 0.1903f));
  height += 0.2f * (newHeight - weather - height);     // smoothing
  if (height > floorNumber * FLOOR_M + CHANGE_M) floorNumber++;
  if (height < floorNumber * FLOOR_M - CHANGE_M) floorNumber--;

  // Weather also changes the pressure, but much more slowly than a lift does.
  // Cancel it by slowly pulling the height to the level of the present floor.
  weather += WEATHER_SHARE * (height - floorNumber * FLOOR_M);

  const char *state = "SAME FLOOR";
  if (floorNumber > 0) state = "ABOVE START";
  if (floorNumber < 0) state = "BELOW START";
  setColour(floorNumber != 0, floorNumber >= 0, false);

  Serial.print("D11,height_m=");
  Serial.print(height, 2);
  Serial.print(",pressure_hPa=");
  Serial.print(pressure, 2);
  Serial.print(",floor=");
  Serial.print(floorNumber);
  Serial.print(",state=");
  Serial.println(state);
}
