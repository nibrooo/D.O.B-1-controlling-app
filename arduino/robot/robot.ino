// D.O.B: ESP32 (built-in Bluetooth) + L298N motor driver + HC-SR04
// HC-SR04 (facing forward): TRIG -> GPIO13, ECHO -> GPIO18 THROUGH A VOLTAGE DIVIDER, VCC -> 5V.
// App sends F,<metres>  L,<degrees>  R,<degrees>  M,<F|B|L|R>  S
// Robot replies OK when a step ends, BLOCK when something is ahead, CLEAR when it has gone.
#include <BluetoothSerial.h>
BluetoothSerial bt;

const int ENA = 14, IN1 = 27, IN2 = 26, ENB = 32, IN3 = 25, IN4 = 33;
const int TRIG = 13, ECHO = 18;

// MEASURE THESE ON YOUR ROBOT
const float MS_PER_METRE = 3333;   // time to drive 1 m at full SPEED
const float MS_PER_DEGREE = 11.1;  // time to turn 1 degree at full SPEED
const int SPEED = 160;             // top speed, 0-255
const int MIN_PWM = 80;            // lowest value that still moves the loaded robot

// SMOOTHNESS: bigger numbers are gentler
const float RAMP_MS = 800;         // time to go from start to full speed, and to slow down
const float STICK_STOP_MS = 400;   // slow-down time when the joystick is released

const int STOP_CM = 30;            // stop when something is closer than this
const int GO_CM = 40;              // carry on when it is farther than this

enum Mode { IDLE, STEP, MANUAL };
Mode mode = IDLE;
int dirL = 0, dirR = 0;            // direction the motors are turning now
int wantL = 0, wantR = 0;          // direction asked for
float level = 0;                   // 0 = stopped, 1 = full speed
float need = 0, done = 0;          // route step length and progress, in full-speed ms
bool near = false, blocked = false;
byte hits = 0;
unsigned long lastRx = 0, lastPing = 0, lastTick = 0;
char line[24];
byte len = 0;

void motors() {
  bool on = level > 0 && !blocked;
  int pwm = on ? MIN_PWM + (int)(level * (SPEED - MIN_PWM)) : 0;
  digitalWrite(IN1, on && dirL > 0); digitalWrite(IN2, on && dirL < 0);
  digitalWrite(IN3, on && dirR > 0); digitalWrite(IN4, on && dirR < 0);
  analogWrite(ENA, dirL ? pwm : 0);
  analogWrite(ENB, dirR ? pwm : 0);
}

void halt() {
  mode = IDLE; level = 0; blocked = false;
  dirL = dirR = wantL = wantR = 0;
  motors();
}

bool setDirection(char d) {
  if (d == 'F')      { wantL = 1;  wantR = 1; }
  else if (d == 'B') { wantL = -1; wantR = -1; }
  else if (d == 'L') { wantL = -1; wantR = 1; }
  else if (d == 'R') { wantL = 1;  wantR = -1; }
  else return false;
  return true;
}

void command() {
  char type = line[0];
  if (type == 'S') {
    if (mode == MANUAL) wantL = wantR = 0;   // joystick released: slow down gently
    else halt();                             // STOP button: stop at once
    return;
  }
  if (len < 3) return;
  if (type == 'M') {
    if (mode != MANUAL) { halt(); mode = MANUAL; }
    if (setDirection(line[2])) lastRx = millis();
    return;
  }
  float v = atof(line + 2);
  if (v <= 0 || (type != 'F' && type != 'L' && type != 'R')) return;
  halt();
  setDirection(type);
  dirL = wantL; dirR = wantR;
  need = v * (type == 'F' ? MS_PER_METRE : MS_PER_DEGREE);
  done = 0;
  mode = STEP;
}

void checkSensor() {
  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  unsigned long us = pulseIn(ECHO, HIGH, 25000);
  long cm = us ? us / 58 : 999;    // no echo = nothing in range
  bool wants = near ? cm <= GO_CM : cm < STOP_CM;
  if (wants == near) hits = 0;
  else if (++hits >= 2) { near = wants; hits = 0; }  // two readings in a row
}

void update(float dt) {
  bool forward = (dirL > 0 && dirR > 0) || (wantL > 0 && wantR > 0);
  bool danger = near && forward && mode != IDLE;
  if (danger && !blocked) { blocked = true; level = 0; bt.println("BLOCK"); }  // stop at once
  else if (!danger && blocked) { blocked = false; bt.println("CLEAR"); }       // then start gently

  if (mode == MANUAL && (wantL || wantR) && millis() - lastRx > 600) halt();   // signal lost

  if (mode == STEP && !blocked) {
    done += level * dt;
    float left = need - done;
    if (left <= 0) {
      halt();
      delay(300);
      bt.println("OK");
      return;
    }
    level = min(level + dt / RAMP_MS, 1.0f);        // speed up
    level = min(level, sqrtf(2 * left / RAMP_MS));   // slow down near the end
    level = max(level, 0.15f);                      // never stall short of the end
  } else if (mode == MANUAL && !blocked) {
    if (dirL != wantL || dirR != wantR) {           // slow down before changing direction
      level -= dt / STICK_STOP_MS;
      if (level <= 0) { level = 0; dirL = wantL; dirR = wantR; }
    } else if (dirL || dirR) {
      level = min(level + dt / RAMP_MS, 1.0f);
    } else level = 0;
  }
  motors();
}

void setup() {
  int pins[] = {ENA, IN1, IN2, ENB, IN3, IN4};
  for (int p : pins) pinMode(p, OUTPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  halt();
  bt.begin("DOB");            // the name your phone will see
}

void loop() {
  while (bt.available()) {
    char c = bt.read();
    if (c == '\n') { line[len] = 0; command(); len = 0; }
    else if (len < sizeof(line) - 1) line[len++] = c;
  }
  if (millis() - lastPing >= 60) { lastPing = millis(); checkSensor(); }
  unsigned long now = millis();
  if (now - lastTick >= 10) { update(now - lastTick); lastTick = now; }
}
