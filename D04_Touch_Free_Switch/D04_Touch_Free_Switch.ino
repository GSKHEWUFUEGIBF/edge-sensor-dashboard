/*
  Demo 4: Touch-Free Switch
  Sensor : APDS-9960 proximity

  The sensor sends out infrared light and measures how much returns from a
  hand. The library gives 0 = very near and 255 = far. Each time a hand comes
  near, the lamp changes between on and off.

  LED : WHITE = lamp on   OFF = lamp off
*/
#include <Arduino_APDS9960.h>

const int NEAR_BELOW = 100;             // a hand is present
const int FAR_ABOVE = 180;              // the hand has gone away

bool lampOn = false;
bool handPresent = true;                // so an object already there does nothing
int switches = 0;
unsigned long lastPrint = 0;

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

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  setColour(false, false, false);
  if (!APDS.begin()) sensorError("APDS-9960");
}

void loop() {
  if (!APDS.proximityAvailable()) return;
  int nearness = APDS.readProximity();
  if (nearness < 0) return;             // reading failed

  if (!handPresent && nearness < NEAR_BELOW) {
    handPresent = true;                 // one hand = one change only
    lampOn = !lampOn;
    switches++;
  }
  if (nearness > FAR_ABOVE) handPresent = false;
  setColour(lampOn, lampOn, lampOn);

  if (millis() - lastPrint > 150) {
    lastPrint = millis();
    Serial.print("D04,proximity=");
    Serial.print(nearness);
    Serial.print(",limit=100,switches=");
    Serial.print(switches);
    Serial.print(",state=");
    Serial.println(lampOn ? "LAMP ON" : "LAMP OFF");
  }
}
