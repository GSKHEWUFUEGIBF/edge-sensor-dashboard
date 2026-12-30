/*
  Demo 5: Touchless Appliance Control
  Sensor : APDS-9960 gesture detection

  Four light detectors see a moving hand at slightly different times. The order
  tells the library the direction of the swipe.

    UP = light on/off    DOWN = fan on/off    LEFT = socket on/off
    RIGHT = everything off

  LED : RED part = light   GREEN part = fan   BLUE part = socket
*/
#include <Arduino_APDS9960.h>

bool lightOn = false, fanOn = false, socketOn = false;
const char *gestureName = "WAITING FOR A SWIPE";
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

void report() {
  lastPrint = millis();
  Serial.print("D05,appliances_on=");
  Serial.print(lightOn + fanOn + socketOn);
  Serial.print(",light=");
  Serial.print(lightOn);
  Serial.print(",fan=");
  Serial.print(fanOn);
  Serial.print(",socket=");
  Serial.print(socketOn);
  Serial.print(",state=");
  Serial.println(gestureName);
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  setColour(false, false, false);
  if (!APDS.begin()) sensorError("APDS-9960");
  APDS.setGestureSensitivity(80);       // 0 to 100, higher = more sensitive
}

void loop() {
  if (APDS.gestureAvailable()) {
    int gesture = APDS.readGesture();
    if (gesture == GESTURE_UP)    { lightOn = !lightOn;   gestureName = "UP"; }
    if (gesture == GESTURE_DOWN)  { fanOn = !fanOn;       gestureName = "DOWN"; }
    if (gesture == GESTURE_LEFT)  { socketOn = !socketOn; gestureName = "LEFT"; }
    if (gesture == GESTURE_RIGHT) { lightOn = fanOn = socketOn = false; gestureName = "RIGHT"; }
    setColour(lightOn, fanOn, socketOn);
    report();
  }
  if (millis() - lastPrint > 300) report();
}
