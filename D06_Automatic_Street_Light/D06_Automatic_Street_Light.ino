/*
  Demo 6: Automatic Street Light
  Sensor : APDS-9960 ambient light (clear channel)

  The board learns the daylight level at the start. It switches the lamp on
  below 30 % of that level and off above 60 %. The gap between the two limits
  stops the lamp flickering at dusk.

  LED : WHITE = street light on   OFF = day   BLUE = learning
  Send n in Serial Monitor (115200 baud) to learn the daylight level again.
*/
#include <Arduino_APDS9960.h>

const float NIGHT_BELOW = 30;           // % of learned daylight
const float DAY_ABOVE = 60;             // % of learned daylight
const int NEEDED = 5;                   // readings in a row before changing
const float MIN_DAYLIGHT = 25;          // darker than this = sensor is covered

float daylight = 1;
bool lampOn = false;
int count = 0;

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

// The board's own LED could light the sensor, so switch it off while measuring
int readLight() {
  int r, g, b, c;
  setColour(false, false, false);
  while (!APDS.colorAvailable()) delay(1);
  APDS.readColor(r, g, b, c);           // drop the reading taken with the LED on
  while (!APDS.colorAvailable()) delay(1);
  APDS.readColor(r, g, b, c);
  setColour(lampOn, lampOn, lampOn);
  return c;
}

void learnDaylight() {
  lampOn = false;
  do {
    Serial.println("D06,light_percent=0,raw=0,limit=30,state=LEARNING");
    setColour(false, false, true);
    delay(1000);
    long sum = 0;
    for (int n = 0; n < 20; n++) sum += readLight();
    daylight = sum / 20.0f;
  } while (daylight < MIN_DAYLIGHT);    // wait until the sensor is uncovered
  count = 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  if (!APDS.begin()) sensorError("APDS-9960");
  learnDaylight();
}

void loop() {
  if (Serial.read() == 'n') learnDaylight();

  int raw = readLight();
  float percent = 100.0f * raw / daylight;
  bool wantsChange = lampOn ? percent > DAY_ABOVE : percent < NIGHT_BELOW;
  count = wantsChange ? count + 1 : 0;  // ignores short shadows
  if (count >= NEEDED) { lampOn = !lampOn; count = 0; }
  setColour(lampOn, lampOn, lampOn);

  Serial.print("D06,light_percent=");
  Serial.print(percent, 1);
  Serial.print(",raw=");
  Serial.print(raw);
  Serial.print(",limit=30,state=");
  Serial.println(lampOn ? "NIGHT" : "DAY");
  delay(100);
}
