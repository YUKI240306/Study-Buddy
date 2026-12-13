// ===== Study Buddy v7: final version =====
// Pomodoro study robot with an alien face.
// Inputs:  ultrasonic sensor (are you at the desk?), LDR (is it too dark?),
//          joystick (choose time, start / pause / stop).
// Outputs: OLED face + timer, RGB LED, buzzer, arm servo, neck servo.
// Talks to Node-RED over USB: sends JSON 4x per second, receives commands.
// Everything is non-blocking (millis), so the robot never freezes.

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Servo.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledOk = false;
Servo armServo;
Servo neckServo;

// ----- pins -----
int trigPin = 9;  int echoPin = 10;
int bluePin = 3;  int greenPin = 5;  int redPin = 6;
int buzzerPin = 4;
int armPin = 7;   int neckPin = 8;
int ldrPin = A0;  int joyXPin = A1;  int joyYPin = A2;  int joyButtonPin = 2;

// ----- settings (desk and dark can be changed from Node-RED) -----
int deskDistance = 90;               // cm: closer than this = you are at the desk
unsigned long graceTime = 15000;     // ms away before the robot says "come back"
int darkThreshold = 600;             // LDR value below this = too dark
unsigned long darkGrace = 5000;      // ms of darkness before the warning

// focus length and the matching break length for each option
const unsigned long focusOptions[] = { 60000UL,  15 * 60000UL, 25 * 60000UL, 45 * 60000UL };  // 1 (test), 15, 25, 45 min
const unsigned long breakOptions[] = { 20000UL,   5 * 60000UL, 10 * 60000UL, 15 * 60000UL };  // 20 s (test), 5, 10, 15 min
int optionIndex = 0;
unsigned long focusLength = 60000UL;

// servo angles
int ARM_REST = 170;  int ARM_A = 40;  int ARM_B = 5;  int HEAD_CENTER = 90;   // arm (right side): 170 = hanging down, 5-40 = raised up and waving

// ----- modes (state machine) -----
const int IDLE = 0;  const int FOCUS = 1;  const int BREAK_TIME = 2;
int mode = IDLE;
bool paused = false;
unsigned long timeLeft = 0;

// ----- helper variables -----
unsigned long lastLoop = 0;  int lastButton = HIGH;
bool joyCentered = true;     unsigned long changedTime = 0;
unsigned long lastSeenTime = 0;    bool isAway = false;  bool wasAway = false;
unsigned long lastBrightTime = 0;  bool tooDark = false; bool wasDark = false;
unsigned long lastPrint = 0;  unsigned long lastDraw = 0;
unsigned long pressStart = 0;  int pressMode = IDLE;  bool longDone = false;
long duration; int distance; int lightValue; int joyX; int joyY; int joyButton;

// ----- commands from Node-RED -----
char cmdBuf[20];  byte cmdLen = 0;

// ===== buzzer (non-blocking beeps) =====
int beepsLeft = 0;  unsigned long beepLen = 0;
bool buzzerOn = false;  unsigned long beepTime = 0;

void beep(int times, unsigned long len) {
  beepsLeft = times;  beepLen = len;  buzzerOn = false;  beepTime = 0;
}

void updateBuzzer(unsigned long now) {
  if (beepsLeft == 0) { digitalWrite(buzzerPin, LOW); return; }
  if (now - beepTime >= beepLen) {          // time to switch on / off
    beepTime = now;
    buzzerOn = !buzzerOn;
    digitalWrite(buzzerPin, buzzerOn ? HIGH : LOW);
    if (!buzzerOn) beepsLeft--;             // one beep = on + off
  }
}

// ===== arm servo (waves) =====
int armSwings = 0;  unsigned long armTime = 0;  bool armAtRest = true;

void waveArm(int times) {
  armSwings = times * 2;  armTime = 0;  armAtRest = false;
}

void updateArm(unsigned long now) {
  if (now - armTime < 250) return;          // one move every 250 ms
  if (armSwings > 0) {
    armTime = now;
    armServo.write((armSwings % 2) ? ARM_A : ARM_B);
    armSwings--;
  } else if (!armAtRest) {
    armTime = now;
    armServo.write(ARM_REST);
    armAtRest = true;
  }
}

// ===== neck servo (shakes "no" / looks around when you are away) =====
int headShakes = 0;  unsigned long headTime = 0;  int headPos = 90;

void shakeHead(int times) {
  headShakes = times * 2;  headTime = 0;
}

void updateHead(unsigned long now, bool searching) {
  int target;
  if (headShakes > 0) {
    if (now - headTime >= 200) { headTime = now; headShakes--; }
    target = (headShakes % 2) ? HEAD_CENTER - 20 : HEAD_CENTER + 20;
    if (headShakes == 0) target = HEAD_CENTER;
  } else if (searching) {
    target = ((now / 1500) % 2) ? HEAD_CENTER - 30 : HEAD_CENTER + 30;   // look left / right
  } else {
    target = HEAD_CENTER;
  }
  if (target != headPos) { headPos = target; neckServo.write(target); }  // only write on change
}

void setColor(int r, int g, int b) {
  digitalWrite(redPin, r);  digitalWrite(greenPin, g);  digitalWrite(bluePin, b);
}

// ===== actions (used by the joystick AND by Node-RED) =====
void startFocus()  { mode = FOCUS; timeLeft = focusLength; paused = false; beep(1, 300); waveArm(1); }
void togglePause() { paused = !paused; beep(1, 80); }
void stopFocus()   { mode = IDLE; timeLeft = 0; paused = false; beep(1, 600); }
void skipBreak()   { mode = IDLE; timeLeft = 0; beep(1, 80); }

// ===== commands from USB =====
// START, PAUSE, STOP, DESK:10-300, DARK:0-1023, TIME:0-3 (only in IDLE)
void handleCommand(char* c) {
  if (strcmp(c, "START") == 0) {
    if (mode == IDLE) startFocus();
  } else if (strcmp(c, "PAUSE") == 0) {
    if (mode == FOCUS) togglePause();
  } else if (strcmp(c, "STOP") == 0) {
    if (mode == FOCUS) stopFocus();
    else if (mode == BREAK_TIME) skipBreak();
  } else if (strncmp(c, "DESK:", 5) == 0) {
    int v = atoi(c + 5);
    if (v >= 10 && v <= 300) deskDistance = v;      // range check
  } else if (strncmp(c, "DARK:", 5) == 0) {
    int v = atoi(c + 5);
    if (v >= 0 && v <= 1023) darkThreshold = v;     // range check
  } else if (strncmp(c, "TIME:", 5) == 0) {
    int v = atoi(c + 5);
    if (mode == IDLE && v >= 0 && v <= 3) { optionIndex = v; changedTime = millis(); beep(1, 40); }
  }
}

// read characters until newline, then handle the whole command
void readCommands() {
  while (Serial.available() > 0) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (cmdLen > 0) {
        cmdBuf[cmdLen] = '\0';
        handleCommand(cmdBuf);
        lastPrint = 0;                 // send new data to Node-RED right away
        cmdLen = 0;
      }
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = ch;           // too long commands are cut off safely
    }
  }
}

// ===== OLED face =====
void drawTop(const char* label, unsigned long ms) {
  display.setTextSize(1);  display.setCursor(0, 4);  display.print(label);
  unsigned long secs = ms / 1000;
  char buf[6];
  sprintf(buf, "%2lu:%02lu", secs / 60, secs % 60);   // mm:ss
  display.setTextSize(2);  display.setCursor(68, 0);  display.print(buf);
}

void drawMsg(const char* msg) {
  display.setTextSize(2);
  int w = strlen(msg) * 12;                     // 12 px per letter at size 2
  display.setCursor((128 - w) / 2, 0);          // centered
  display.print(msg);
}

void eyes(int h, int dx) {                      // h = eye height (small = blink), dx = look left / right
  int r = (h / 2 < 6) ? h / 2 : 6;
  display.fillRoundRect(36 + dx, 36 - h / 2, 18, h, r, SSD1306_WHITE);
  display.fillRoundRect(74 + dx, 36 - h / 2, 18, h, r, SSD1306_WHITE);
}

void happyEyes() {                              // ^ ^
  for (int x = 36; x <= 74; x += 38) {
    display.drawLine(x, 40, x + 9, 30, SSD1306_WHITE);
    display.drawLine(x + 9, 30, x + 18, 40, SSD1306_WHITE);
  }
}

void smile() {
  display.drawLine(50, 54, 54, 58, SSD1306_WHITE);
  display.drawLine(54, 58, 74, 58, SSD1306_WHITE);
  display.drawLine(74, 58, 78, 54, SSD1306_WHITE);
}
void flatMouth() { display.drawLine(56, 56, 72, 56, SSD1306_WHITE); }
void oMouth()    { display.drawCircle(64, 56, 4, SSD1306_WHITE); }

void drawFace(unsigned long now) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  bool blinkNow = (now % 4000 < 150);           // blink for 150 ms every 4 s

  if (mode == IDLE) {
    drawTop("SET", focusLength);
    eyes(blinkNow ? 2 : 24, 0);  smile();
  } else if (mode == FOCUS) {
    if (paused) {
      drawTop("PAUSE", timeLeft);
      eyes(2, 0);  flatMouth();
    } else if (isAway) {
      drawMsg("COME BACK!");
      eyes(20, ((now / 600) % 2) ? -10 : 10);  oMouth();
    } else if (tooDark) {
      drawMsg("TOO DARK!");
      eyes(6, 0);  flatMouth();
    } else {
      drawTop("FOCUS", timeLeft);
      eyes(blinkNow ? 2 : 14, 0);  flatMouth();
    }
  } else {
    drawTop("BREAK", timeLeft);
    happyEyes();  smile();
  }
  display.display();
}

void setup() {
  Serial.begin(115200);                  // same speed as in Node-RED
  pinMode(trigPin, OUTPUT);  pinMode(echoPin, INPUT);
  pinMode(redPin, OUTPUT);   pinMode(greenPin, OUTPUT);  pinMode(bluePin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(joyButtonPin, INPUT_PULLUP);   // button reads LOW when pressed

  armServo.attach(armPin);   armServo.write(ARM_REST);
  neckServo.attach(neckPin); neckServo.write(HEAD_CENTER);

  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledOk) Wire.setClock(400000);     // faster I2C for a smooth face

  beep(2, 100);                          // hello!
  waveArm(1);
}

void loop() {
  unsigned long now = millis();
  unsigned long passed = now - lastLoop;
  lastLoop = now;

  // ===== 0. commands from Node-RED =====
  readCommands();

  // ===== 1. read sensors =====
  digitalWrite(trigPin, LOW);  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  duration = pulseIn(echoPin, HIGH, 30000);     // timeout 30 ms (about 5 m)
  distance = duration * 0.034 / 2;              // sound: 0.034 cm/us, there and back
  lightValue = analogRead(ldrPin);              // 10-bit ADC: 0..1023 (0..5 V)
  joyX = analogRead(joyXPin);
  joyY = analogRead(joyYPin);
  joyButton = digitalRead(joyButtonPin);

  // ===== 2. at the desk? =====
  if (distance > 0 && distance <= deskDistance) lastSeenTime = now;
  isAway = (now - lastSeenTime > graceTime);

  // ===== 3. enough light? =====
  if (lightValue >= darkThreshold) lastBrightTime = now;
  tooDark = (now - lastBrightTime > darkGrace);

  // ===== 4. choose focus time with the joystick (only in IDLE) =====
  if (mode == IDLE && joyCentered) {
    if (joyX < 100) {                 // joystick up = more time
      if (optionIndex < 3) optionIndex++;
      joyCentered = false; changedTime = now; beep(1, 40);
    } else if (joyX > 900) {          // joystick down = less time
      if (optionIndex > 0) optionIndex--;
      joyCentered = false; changedTime = now; beep(1, 40);
    }
  }
  if (joyX > 400 && joyX < 600) joyCentered = true;   // back in the middle
  focusLength = focusOptions[optionIndex];

  // ===== 5. joystick button: short = start / pause / skip, hold 2 s = stop =====
  if (joyButton == LOW && lastButton == HIGH) {
    pressStart = now;  pressMode = mode;  longDone = false;
    if (mode == IDLE) startFocus();
    else if (mode == FOCUS) togglePause();
    else if (mode == BREAK_TIME) skipBreak();
  }
  if (joyButton == LOW && !longDone && pressMode == FOCUS && now - pressStart >= 2000) {
    stopFocus();  longDone = true;
  }
  lastButton = joyButton;

  // ===== 6. timer (stops while paused or away) =====
  if (mode == FOCUS && !paused && !isAway) {
    if (timeLeft > passed) timeLeft -= passed;
    else {
      mode = BREAK_TIME; timeLeft = breakOptions[optionIndex];   // break matches the chosen focus time
      beep(3, 150);  waveArm(3);
    }
  } else if (mode == BREAK_TIME) {
    if (timeLeft > passed) timeLeft -= passed;
    else {
      mode = IDLE; timeLeft = 0;
      beep(2, 400);  waveArm(1);
    }
  }

  // ===== 7. warnings (only once, when it starts) =====
  bool focusing = (mode == FOCUS && !paused);
  if (focusing && isAway && !wasAway) beep(2, 100);
  wasAway = isAway;
  if (focusing && !isAway && tooDark && !wasDark) {
    beep(1, 500);  shakeHead(3);
  }
  wasDark = tooDark;

  // ===== 8. RGB LED =====
  // blue = focus, blinking blue = away, red = too dark, purple = pause, green = break
  bool blink = (now / 250) % 2;
  if (mode == IDLE) {
    if (now - changedTime < 300) setColor(LOW, LOW, HIGH);   // short flash when time changes
    else setColor(LOW, LOW, LOW);
  } else if (mode == FOCUS) {
    if (paused)       setColor(HIGH, LOW, HIGH);
    else if (isAway)  setColor(LOW, LOW, blink);
    else if (tooDark) setColor(HIGH, LOW, LOW);
    else              setColor(LOW, LOW, HIGH);
  } else if (mode == BREAK_TIME) {
    setColor(LOW, HIGH, LOW);
  }

  // ===== 9. movement + sound =====
  updateBuzzer(now);
  updateArm(now);
  updateHead(now, focusing && isAway);

  // ===== 10. OLED (10x per second) =====
  if (oledOk && now - lastDraw >= 100) {
    lastDraw = now;
    drawFace(now);
  }

  // ===== 11. data for Node-RED (JSON), 4x per second =====
  // {"mode":"FOCUS","left":874,"focusMin":15,"opt":1,"dist":53,"light":760,"away":0,"dark":0,"desk":90,"darkTh":600}
  if (now - lastPrint >= 250) {
    lastPrint = now;
    Serial.print(F("{\"mode\":\""));
    if (mode == IDLE) Serial.print(F("IDLE"));
    else if (mode == FOCUS) Serial.print(paused ? F("PAUSE") : F("FOCUS"));
    else Serial.print(F("BREAK"));
    Serial.print(F("\",\"left\":"));    Serial.print((mode == IDLE ? focusLength : timeLeft) / 1000);
    Serial.print(F(",\"focusMin\":"));  Serial.print(focusLength / 60000);
    Serial.print(F(",\"opt\":"));       Serial.print(optionIndex);
    Serial.print(F(",\"dist\":"));      Serial.print(distance);
    Serial.print(F(",\"light\":"));     Serial.print(lightValue);
    Serial.print(F(",\"away\":"));      Serial.print(isAway ? 1 : 0);
    Serial.print(F(",\"dark\":"));      Serial.print(tooDark ? 1 : 0);
    Serial.print(F(",\"desk\":"));      Serial.print(deskDistance);
    Serial.print(F(",\"darkTh\":"));    Serial.print(darkThreshold);
    Serial.println(F("}"));
  }

  delay(50);   // short pause, keeps the loop at about 20 times per second
}