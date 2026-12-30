/*
  Demo 1: Transformer / Pole Tilt Alarm
  Sensor : BMI270 accelerometer (3-axis acceleration)

  A still accelerometer measures only gravity. The board learns the gravity
  direction when the pole is upright, then finds the angle between that
  direction and the present one. A tilt that lasts 1 second raises the alarm.

  LED : BLUE = learning   GREEN = upright   RED = tilted
  Send n in Serial Monitor (115200 baud) to learn the upright position again.
*/
#include <Arduino_BMI270_BMM150.h>

const float ALARM_DEG = 15;             // tilt that raises the alarm
const float CLEAR_DEG = 12;             // tilt below which it clears
const unsigned long HOLD_MS = 1000;     // the tilt must last this long
const float STILL_G = 0.1;              // more change than this = being moved

float ux, uy, uz;                       // gravity direction when upright
float ax, ay, az;                       // smoothed acceleration, in g
bool alarmOn = false;
unsigned long tiltStart = 0, lastPrint = 0;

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

void learnUpright() {
  setColour(false, false, true);
  float x, y, z, sx, sy, sz, biggestMove;
  do {                                  // repeat until the board is still
    Serial.println("D01,tilt_deg=0,limit=15,state=LEARNING");
    while (!IMU.accelerationAvailable()) delay(1);
    IMU.readAcceleration(ax, ay, az);   // first reading, to compare with
    sx = sy = sz = biggestMove = 0;
    for (int n = 0; n < 200;) {
      if (IMU.accelerationAvailable() && IMU.readAcceleration(x, y, z)) {
        sx += x; sy += y; sz += z;
        biggestMove = max(biggestMove, fabsf(x - ax) + fabsf(y - ay) + fabsf(z - az));
        n++;
      }
    }
  } while (biggestMove > STILL_G);
  ux = ax = sx / 200;
  uy = ay = sy / 200;
  uz = az = sz / 200;
  alarmOn = false;
  tiltStart = 0;
}

// Angle between the learned and present gravity directions
float tiltAngle() {
  float dot = ax * ux + ay * uy + az * uz;
  float lengths = sqrtf((ax * ax + ay * ay + az * az) * (ux * ux + uy * uy + uz * uz));
  if (lengths == 0) return 0;
  return acosf(constrain(dot / lengths, -1.0f, 1.0f)) * 180 / PI;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  if (!IMU.begin()) sensorError("BMI270");
  delay(1000);
  learnUpright();
}

void loop() {
  if (Serial.read() == 'n') learnUpright();

  float x, y, z;
  if (!IMU.accelerationAvailable() || !IMU.readAcceleration(x, y, z)) return;
  ax += 0.1f * (x - ax);                // smoothing removes short vibrations
  ay += 0.1f * (y - ay);
  az += 0.1f * (z - az);
  float tilt = tiltAngle();

  if (tilt < ALARM_DEG) tiltStart = 0;
  else if (tiltStart == 0) tiltStart = millis();
  if (tiltStart != 0 && millis() - tiltStart > HOLD_MS) alarmOn = true;
  if (tilt < CLEAR_DEG) alarmOn = false;
  setColour(alarmOn, !alarmOn, false);

  if (millis() - lastPrint > 200) {
    lastPrint = millis();
    Serial.print("D01,tilt_deg=");
    Serial.print(tilt, 1);
    Serial.print(",limit=15,state=");
    Serial.println(alarmOn ? "TILTED" : "UPRIGHT");
  }
}
