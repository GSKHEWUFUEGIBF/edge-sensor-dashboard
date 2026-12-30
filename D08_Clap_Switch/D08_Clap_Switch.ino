/*
  Demo 8: Clap Switch
  Sensor : MP34DT06JTR microphone (audio / sound)

  Every 16 ms the board finds the loudest sample. A clap is much louder than
  the background, starts almost instantly and ends quickly. Talking and music
  build up more slowly or last longer, so they are ignored.

  LED : WHITE = lamp on   OFF = lamp off
*/
#include <PDM.h>

const int MIN_LEVEL = 4000;             // quietest sound that can be a clap
const float TIMES_LOUDER = 6;           // must be this much above background
const int SUDDEN_JUMP = 4;              // times louder than 16 ms before
const unsigned long LONGEST_CLAP_MS = 150;

short sound[256];                       // 256 samples at 16 kHz = 16 ms
volatile int ready = 0;
float background = 300;
bool lampOn = false, loud = false, sudden = false;
int claps = 0, highest = 0, previous = 0;
unsigned long loudStart = 0, lastPrint = 0;
float limitAtStart = 0;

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

// Called automatically whenever a new block of sound is ready
void onSound() {
  int bytes = min(PDM.available(), (int)sizeof(sound));
  PDM.read(sound, bytes);
  ready = bytes / 2;
}

void setup() {
  Serial.begin(115200);
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  setColour(false, false, false);
  PDM.onReceive(onSound);
  if (!PDM.begin(1, 16000)) sensorError("microphone");
  delay(1000);                          // ignore the switch-on click
  ready = 0;
}

void loop() {
  if (ready == 0) return;
  int samples = ready;
  int level = 0;
  for (int i = 0; i < samples; i++) level = max(level, abs((int)sound[i]));
  ready = 0;
  highest = max(highest, level);

  float limit = max((float)MIN_LEVEL, TIMES_LOUDER * background);
  if (!loud && level > limit) {
    loud = true;
    sudden = level > SUDDEN_JUMP * previous;
    loudStart = millis();
    limitAtStart = limit;
  } else if (loud && level < limitAtStart / 2) {
    loud = false;
    if (sudden && millis() - loudStart < LONGEST_CLAP_MS) {
      lampOn = !lampOn;
      claps++;
    }
  }
  // Follow the background slowly, but not during a clap
  if (!loud || millis() - loudStart > LONGEST_CLAP_MS) background += 0.02f * (level - background);
  previous = level;
  setColour(lampOn, lampOn, lampOn);

  if (millis() - lastPrint > 150) {
    lastPrint = millis();
    Serial.print("D08,loudness=");
    Serial.print(highest);
    Serial.print(",limit=");
    Serial.print(limit, 0);
    Serial.print(",claps=");
    Serial.print(claps);
    Serial.print(",state=");
    Serial.println(lampOn ? "LAMP ON" : "LAMP OFF");
    highest = 0;
  }
}
