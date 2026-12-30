/*
  Demo 2: Valve / Isolator Handle Position Tracker
  Sensor : BMI270 gyroscope (3-axis angular velocity)

  The board lies flat on the handle. The gyroscope gives the turning speed in
  degrees per second. Adding speed x time gives the angle turned:
  0 degrees = closed, 90 degrees = open.

  LED : BLUE = learning   GREEN = closed   YELLOW = partly open   RED = open
  Send n in Serial Monitor (115200 baud) with the handle closed to start again.
*/
#include <Arduino_BMI270_BMM150.h>

const float CLOSED_BELOW = 20;          // degrees
const float OPEN_ABOVE = 70;            // degrees
const float STILL_DPS = 1.0;            // slower than this counts as not moving
const float END_STOP = 100;             // a quarter-turn handle cannot go further

float offsetZ = 0;                      // gyroscope reading when still
float angle = 0;
unsigned long lastTime = 0, lastPrint = 0;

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

// A still gyroscope does not read exactly zero, so measure that error first
void learnClosed() {
  setColour(false, false, true);
  float x, y, z, sum, low, high;
  do {                                  // repeat if the board was moved
    Serial.println("D02,angle_deg=0,speed_dps=0,state=LEARNING");
    sum = 0; low = 1e6; high = -1e6;
    for (int n = 0; n < 200;) {
      if (IMU.gyroscopeAvailable() && IMU.readGyroscope(x, y, z)) {
        sum += z;
        low = min(low, z);
        high = max(high, z);
        n++;
      }
    }
  } while (high - low > 5);
  offsetZ = sum / 200;
  angle = 0;
  lastTime = micros();
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  if (!IMU.begin()) sensorError("BMI270");
  delay(1000);
  learnClosed();
}

void loop() {
  if (Serial.read() == 'n') learnClosed();

  float x, y, z;
  if (!IMU.gyroscopeAvailable() || !IMU.readGyroscope(x, y, z)) return;
  unsigned long now = micros();
  float seconds = (now - lastTime) / 1000000.0f;
  lastTime = now;
  float speed = z - offsetZ;
  if (fabsf(speed) < STILL_DPS) speed = 0;   // stops slow drift
  angle = constrain(angle + speed * seconds, -END_STOP, END_STOP);

  float turned = fabsf(angle);          // works for either turning direction
  const char *state = "PARTLY OPEN";
  if (turned < CLOSED_BELOW) state = "CLOSED";
  if (turned > OPEN_ABOVE) state = "OPEN";
  setColour(turned >= CLOSED_BELOW, turned <= OPEN_ABOVE, false);

  if (millis() - lastPrint > 200) {
    lastPrint = millis();
    Serial.print("D02,angle_deg=");
    Serial.print(turned, 1);
    Serial.print(",speed_dps=");
    Serial.print(speed, 1);
    Serial.print(",state=");
    Serial.println(state);
  }
}
