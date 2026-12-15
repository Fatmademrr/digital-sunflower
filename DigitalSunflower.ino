/*
  Digital Sunflower - Autonomous Solar Tracking System
  Embedded Systems Lab project, Hacettepe University

  Keeps a solar panel facing the sun. Four light sensors (LDRs) sit around a
  cross-shaped divider on the panel. When the panel is off target, the divider
  shades some of them, and the difference shows which way to turn.

  At night the panel goes back to the east and waits for sunrise, like a real
  sunflower.

  Board:   Arduino Uno
  Library: Servo (included with the Arduino IDE)
  Wiring and calibration are described in README.md.
*/

#include <Servo.h>

// ===== Wiring =====

// true:  4 LDRs + 2 servos, moves left-right and up-down
// false: 2 LDRs + 1 servo, moves left-right only (uses the two TOP pins)
const bool DUAL_AXIS = true;

// Positions as seen from behind the panel, looking at the sun.
const byte LDR_TOP_LEFT     = A0;
const byte LDR_TOP_RIGHT    = A1;
const byte LDR_BOTTOM_LEFT  = A2;
const byte LDR_BOTTOM_RIGHT = A3;

// Each LDR is wired as 5V -- LDR -- analog pin -- resistor -- GND.
const float LDR_RESISTOR = 10000;  // ohms

const byte PAN_SERVO_PIN  = 9;     // left-right
const byte TILT_SERVO_PIN = 10;    // up-down

// ===== Mount (servo degrees) =====

// 1 if a larger angle turns the panel left (pan) or up (tilt).
// If an axis runs away from the light, change it to -1.
const int PAN_DIRECTION  = 1;
const int TILT_DIRECTION = 1;

const int PAN_MIN  = 10;
const int PAN_MAX  = 170;
const int TILT_MIN = 15;
const int TILT_MAX = 90;

// Night position: east and low, ready for sunrise. The tracker is set up
// facing south, so east is on its left.
const int PAN_NIGHT  = PAN_DIRECTION  > 0 ? PAN_MAX  : PAN_MIN;
const int TILT_NIGHT = TILT_DIRECTION > 0 ? TILT_MIN : TILT_MAX;

// ===== Control =====

const unsigned long UPDATE_MS = 40;
const unsigned long REPORT_MS = 500;
const byte SAMPLES = 16;      // readings averaged per LDR

// Light difference between two sides: 0 is equal, 1 is all light on one side.
// An axis starts turning above START and goes on until it is below STOP. The
// gap keeps the servos at rest most of the time, and small differences between
// the LDRs themselves do not make the panel drift under a cloudy sky.
const float START_DIFFERENCE = 0.15;
const float STOP_DIFFERENCE  = 0.03;

const float GAIN     = 5.0;   // degrees per update at a difference of 1
const float MAX_STEP = 1.5;   // degrees per update

// Light levels in microsiemens, see readLight().
const float NIGHT_LEVEL = 30;
const float DAY_LEVEL   = 100;
const unsigned long NIGHT_DELAY_MS = 60000;  // a passing shadow is not night

// ===== State =====

Servo panServo;
Servo tiltServo;

float panAngle  = (PAN_MIN + PAN_MAX) / 2.0;
float tiltAngle = (TILT_MIN + TILT_MAX) / 2.0;

float topLeft, topRight, bottomLeft, bottomRight;

bool panMoving  = false;
bool tiltMoving = false;
bool isNight    = false;
unsigned long lastUpdate = 0;
unsigned long lastReport = 0;
unsigned long lastLight  = 0;  // last time it was brighter than NIGHT_LEVEL

void setup() {
  Serial.begin(9600);

  // Set the angles before attaching, so the servos start at the right place.
  moveServos();
  panServo.attach(PAN_SERVO_PIN);
  if (DUAL_AXIS) tiltServo.attach(TILT_SERVO_PIN);
}

void loop() {
  unsigned long now = millis();
  if (now - lastUpdate < UPDATE_MS) return;
  lastUpdate = now;

  readSensors();
  float light = (topLeft + topRight + bottomLeft + bottomRight) / 4;
  updateDayNight(light, now);

  if (isNight) {
    goToNightPosition();
  } else if (light >= NIGHT_LEVEL) {
    followSun();
  }
  moveServos();

  if (now - lastReport >= REPORT_MS) {
    lastReport = now;
    report();
  }
}

// ===== Sensors =====

void readSensors() {
  topLeft  = readLight(LDR_TOP_LEFT);
  topRight = readLight(LDR_TOP_RIGHT);

  // With only two LDRs, top and bottom are equal, so the tilt never moves.
  bottomLeft  = DUAL_AXIS ? readLight(LDR_BOTTOM_LEFT)  : topLeft;
  bottomRight = DUAL_AXIS ? readLight(LDR_BOTTOM_RIGHT) : topRight;
}

// Returns the conductance of an LDR in microsiemens: more light, higher value.
// The raw reading flattens out near 1023 in direct sun, which hides the
// difference between the sensors. Conductance does not.
float readLight(byte pin) {
  long sum = 0;
  for (byte i = 0; i < SAMPLES; i++) sum += analogRead(pin);
  float reading = (float)sum / SAMPLES;
  return 1e6 * reading / (LDR_RESISTOR * (1024 - reading));
}

// ===== Day and night =====

// Night starts after a full NIGHT_DELAY_MS of darkness. Day needs a brighter
// level than night, so the mode does not flicker at dusk.
void updateDayNight(float light, unsigned long now) {
  if (isNight) {
    if (light >= DAY_LEVEL) isNight = false;
  } else if (light >= NIGHT_LEVEL) {
    lastLight = now;
  } else if (now - lastLight >= NIGHT_DELAY_MS) {
    isNight = true;
  }
}

// ===== Angles =====

// Turns each axis towards its brighter side.
void followSun() {
  float total     = topLeft + topRight + bottomLeft + bottomRight;
  float panError  = ((topLeft + bottomLeft) - (topRight + bottomRight)) / total;
  float tiltError = ((topLeft + topRight) - (bottomLeft + bottomRight)) / total;

  turnAxis(panAngle,  panMoving,  PAN_DIRECTION  * panError,  PAN_MIN,  PAN_MAX);
  turnAxis(tiltAngle, tiltMoving, TILT_DIRECTION * tiltError, TILT_MIN, TILT_MAX);
}

// Moves one axis by a step that grows with the light difference (-1 to 1).
void turnAxis(float &angle, bool &moving, float error, int minAngle, int maxAngle) {
  if (fabs(error) > START_DIFFERENCE) moving = true;
  if (fabs(error) < STOP_DIFFERENCE)  moving = false;
  if (!moving) return;

  angle += constrain(GAIN * error, -MAX_STEP, MAX_STEP);
  if (angle <= minAngle || angle >= maxAngle) {
    angle = constrain(angle, minAngle, maxAngle);
    moving = false;  // end of the range
  }
}

void goToNightPosition() {
  panMoving = tiltMoving = false;
  panAngle  += constrain(PAN_NIGHT  - panAngle,  -MAX_STEP, MAX_STEP);
  tiltAngle += constrain(TILT_NIGHT - tiltAngle, -MAX_STEP, MAX_STEP);
}

// ===== Output =====

void moveServos() {
  panServo.write(round(panAngle));
  tiltServo.write(round(tiltAngle));
}

// One line that works in both the Serial Monitor and the Serial Plotter.
void report() {
  Serial.print(F("TL:"));     Serial.print(topLeft, 0);
  Serial.print(F(" TR:"));    Serial.print(topRight, 0);
  Serial.print(F(" BL:"));    Serial.print(bottomLeft, 0);
  Serial.print(F(" BR:"));    Serial.print(bottomRight, 0);
  Serial.print(F(" pan:"));   Serial.print(panAngle, 0);
  Serial.print(F(" tilt:"));  Serial.print(tiltAngle, 0);
  Serial.print(F(" night:")); Serial.println(isNight);
}
