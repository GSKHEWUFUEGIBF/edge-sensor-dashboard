/*
  Demo 7: Wire Colour Identifier (R, Y, B phases and green earth)
  Sensor : APDS-9960 RGB colour, with proximity to know a sample is present

  The board's LED lights the sample white and the sensor measures the reflected
  red, green and blue. Each is divided by the reading from white paper, then
  turned into a share of the total. The nearest stored colour is the answer.

  LED : shows the colour found, off if there is no sample

  Hold the sample about 1 cm above the sensor, then send (115200 baud):
    n = learn white paper FIRST
    r, y, g, b = teach your own red, yellow, green or blue sample
*/
#include <Arduino_APDS9960.h>
#include <Wire.h>

const int SAMPLE_NEAR = 200;            // proximity below this = sample present
const float MAX_DISTANCE = 0.15;        // further than this = unknown colour

const int COLOURS = 5;
const char *names[COLOURS] = {"RED", "YELLOW", "GREEN", "BLUE", "WHITE"};
const char keys[COLOURS + 1] = "rygbn";
float stored[COLOURS][3] = {            // starting shares of red, green, blue
  {0.55, 0.22, 0.23}, {0.42, 0.38, 0.20}, {0.25, 0.45, 0.30},
  {0.20, 0.30, 0.50}, {0.333, 0.333, 0.333}};
float white[3] = {1, 1, 1};             // reading from white paper
bool whiteLearned = false;
float raw[3], share[3];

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

// Light the sample white and read it. Returns the proximity value.
int measure() {
  setColour(true, true, true);
  int r, g, b, c;
  while (!APDS.colorAvailable()) delay(1);
  APDS.readColor(r, g, b, c);           // drop the reading from before the light
  while (!APDS.colorAvailable()) delay(1);
  APDS.readColor(r, g, b, c);
  while (!APDS.proximityAvailable()) delay(1);
  int nearness = APDS.readProximity();
  setColour(false, false, false);
  raw[0] = r; raw[1] = g; raw[2] = b;
  return nearness;
}

void findShares() {
  float total = 0;
  for (int i = 0; i < 3; i++) total += raw[i] / white[i];
  for (int i = 0; i < 3; i++) share[i] = total > 0 ? raw[i] / white[i] / total : 0;
}

// Nearest stored colour, or -1 if none is close enough
int classify() {
  int best = -1;
  float bestDistance = MAX_DISTANCE;
  for (int k = 0; k < COLOURS; k++) {
    float sum = 0;
    for (int i = 0; i < 3; i++) sum += sq(share[i] - stored[k][i]);
    if (sqrtf(sum) < bestDistance) { bestDistance = sqrtf(sum); best = k; }
  }
  return best;
}

void learn(int k) {
  Serial.println("D07,red_percent=0,green_percent=0,blue_percent=0,proximity=0,state=LEARNING");
  float sum[3] = {0, 0, 0};
  for (int n = 0; n < 5; n++) {
    measure();
    if (k != 4) findShares();
    for (int i = 0; i < 3; i++) sum[i] += (k == 4) ? raw[i] : share[i];
  }
  for (int i = 0; i < 3; i++) {
    if (k == 4) white[i] = max(1.0f, sum[i] / 5);
    else stored[k][i] = sum[i] / 5;
  }
  if (k == 4) whiteLearned = true;
  Serial.print("Learned ");
  Serial.println(names[k]);
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  if (!APDS.begin()) sensorError("APDS-9960");

  // The library measures light for 10 ms, too short for this weak light.
  // 36 steps of 2.78 ms = 100 ms gives about 9 times more signal.
  Wire1.beginTransmission(0x39);        // I2C address of the APDS-9960
  Wire1.write(0x81);                    // ATIME register
  Wire1.write(256 - 36);
  Wire1.endTransmission();
}

void loop() {
  int key = Serial.read();
  for (int k = 0; k < COLOURS; k++) if (key == keys[k]) learn(k);

  int nearness = measure();
  findShares();
  const char *state = "NO SAMPLE";
  if (!whiteLearned) {
    state = "LEARN WHITE FIRST";
  } else if (nearness >= 0 && nearness < SAMPLE_NEAR) {
    int k = classify();
    state = k < 0 ? "UNKNOWN" : names[k];
    if (k >= 0) setColour(k == 0 || k == 1 || k == 4, k == 1 || k == 2 || k == 4, k >= 3);
  }
  Serial.print("D07,red_percent=");
  Serial.print(100 * share[0], 0);
  Serial.print(",green_percent=");
  Serial.print(100 * share[1], 0);
  Serial.print(",blue_percent=");
  Serial.print(100 * share[2], 0);
  Serial.print(",proximity=");
  Serial.print(nearness);
  Serial.print(",state=");
  Serial.println(state);
  delay(300);                           // time to see the result on the LED
}
