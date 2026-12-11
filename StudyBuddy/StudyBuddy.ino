// ===== Study Buddy v4: sensors + RGB + buzzer + OLED + servos + JSON for Node-RED =====
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Servo.h>
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledOk = false;
Servo armServo;    // лапка
Servo neckServo;   // шия

// ----- піни -----
int trigPin = 9;  int echoPin = 10;
int bluePin = 3;  int greenPin = 5;  int redPin = 6;
int buzzerPin = 4;
int armPin = 7;   int neckPin = 8;
int ldrPin = A0;  int joyXPin = A1;  int joyYPin = A2;  int joyButtonPin = 2;
// OLED: SDA = A4, SCL = A5

// ----- налаштування -----
int deskDistance = 90;
unsigned long graceTime = 15000;
unsigned long breakLength = 20000;     // ТЕСТ: 20 с (потім 5*60000UL)
int darkThreshold = 600;
unsigned long darkGrace = 5000;
unsigned long focusOptions[] = {60000UL, 15 * 60000UL, 25 * 60000UL, 45 * 60000UL};
int optionIndex = 0;
unsigned long focusLength = 60000UL;

// кути серво (підбереш, коли поставиш у корпус)
int ARM_REST = 90;    // лапка в спокої
int ARM_A = 40;       // махання: одна сторона
int ARM_B = 140;      // махання: інша сторона
int HEAD_CENTER = 90;

// ----- режими -----
const int IDLE = 0;  const int FOCUS = 1;  const int BREAK_TIME = 2;
int mode = IDLE;
bool paused = false;
unsigned long timeLeft = 0;

// ----- допоміжні -----
unsigned long lastLoop = 0;  int lastButton = HIGH;
bool joyCentered = true;     unsigned long changedTime = 0;
unsigned long lastSeenTime = 0;    bool isAway = false;  bool wasAway = false;
unsigned long lastBrightTime = 0;  bool tooDark = false; bool wasDark = false;
unsigned long lastPrint = 0;  unsigned long lastDraw = 0;
unsigned long pressStart = 0;  int pressMode = IDLE;  bool longDone = false;
long duration; int distance; int lightValue; int joyX; int joyY; int joyButton;

// ----- пищалка -----
int beepsLeft = 0;  unsigned long beepLen = 0;
bool buzzerOn = false;  unsigned long beepTime = 0;

void beep(int times, unsigned long len) {
  beepsLeft = times;  beepLen = len;  buzzerOn = false;  beepTime = 0;
}

void updateBuzzer(unsigned long now) {
  if (beepsLeft == 0) { digitalWrite(buzzerPin, LOW); return; }
  if (now - beepTime >= beepLen) {
    beepTime = now;
    buzzerOn = !buzzerOn;
    digitalWrite(buzzerPin, buzzerOn ? HIGH : LOW);
    if (!buzzerOn) beepsLeft--;
  }
}

// ----- лапка (махає, не зупиняючи програму) -----
int armSwings = 0;  unsigned long armTime = 0;  bool armAtRest = true;

void waveArm(int times) {
  armSwings = times * 2;  armTime = 0;  armAtRest = false;
}

void updateArm(unsigned long now) {
  if (now - armTime < 250) return;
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

// ----- голова -----
int headShakes = 0;  unsigned long headTime = 0;  int headPos = 90;

void shakeHead(int times) {            // "ні-ні"
  headShakes = times * 2;  headTime = 0;
}

void updateHead(unsigned long now, bool searching) {
  int target;
  if (headShakes > 0) {                          // хитає "ні-ні"
    if (now - headTime >= 200) { headTime = now; headShakes--; }
    target = (headShakes % 2) ? HEAD_CENTER - 20 : HEAD_CENTER + 20;
    if (headShakes == 0) target = HEAD_CENTER;
  } else if (searching) {                        // шукає тебе
    target = ((now / 1500) % 2) ? HEAD_CENTER - 30 : HEAD_CENTER + 30;
  } else {
    target = HEAD_CENTER;                        // дивиться прямо
  }
  if (target != headPos) { headPos = target; neckServo.write(target); }
}

void setColor(int r, int g, int b) {
  digitalWrite(redPin, r);  digitalWrite(greenPin, g);  digitalWrite(bluePin, b);
}

// ===== обличчя =====
void drawTop(const char* label, unsigned long ms) {
  display.setTextSize(1);  display.setCursor(0, 4);  display.print(label);
  unsigned long secs = ms / 1000;
  char buf[6];
  sprintf(buf, "%2lu:%02lu", secs / 60, secs % 60);
  display.setTextSize(2);  display.setCursor(68, 0);  display.print(buf);
}

void drawMsg(const char* msg) {
  display.setTextSize(2);
  int w = strlen(msg) * 12;
  display.setCursor((128 - w) / 2, 0);
  display.print(msg);
}

void eyes(int h, int dx) {
  int r = (h / 2 < 6) ? h / 2 : 6;
  display.fillRoundRect(36 + dx, 36 - h / 2, 18, h, r, SSD1306_WHITE);
  display.fillRoundRect(74 + dx, 36 - h / 2, 18, h, r, SSD1306_WHITE);
}

void happyEyes() {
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
  bool blinkNow = (now % 4000 < 150);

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
  Serial.begin(9600);
  pinMode(trigPin, OUTPUT);  pinMode(echoPin, INPUT);
  pinMode(redPin, OUTPUT);   pinMode(greenPin, OUTPUT);  pinMode(bluePin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(joyButtonPin, INPUT_PULLUP);

  armServo.attach(armPin);   armServo.write(ARM_REST);
  neckServo.attach(neckPin); neckServo.write(HEAD_CENTER);

  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledOk) Wire.setClock(400000);

  beep(2, 100);
  waveArm(1);     // привітання 👋
}

void loop() {
  unsigned long now = millis();
  unsigned long passed = now - lastLoop;
  lastLoop = now;

  // ===== 1. датчики =====
  digitalWrite(trigPin, LOW);  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  duration = pulseIn(echoPin, HIGH, 30000);
  distance = duration * 0.034 / 2;
  lightValue = analogRead(ldrPin);
  joyX = analogRead(joyXPin);
  joyY = analogRead(joyYPin);
  joyButton = digitalRead(joyButtonPin);

  // ===== 2. за столом? =====
  if (distance > 0 && distance <= deskDistance) lastSeenTime = now;
  isAway = (now - lastSeenTime > graceTime);

  // ===== 3. світло =====
  if (lightValue >= darkThreshold) lastBrightTime = now;
  tooDark = (now - lastBrightTime > darkGrace);

  // ===== 4. вибір часу джойстиком =====
  if (mode == IDLE && joyCentered) {
    if (joyX > 900) {
      if (optionIndex < 3) optionIndex++;
      joyCentered = false; changedTime = now; beep(1, 40);
    } else if (joyX < 100) {
      if (optionIndex > 0) optionIndex--;
      joyCentered = false; changedTime = now; beep(1, 40);
    }
  }
  if (joyX > 400 && joyX < 600) joyCentered = true;
  focusLength = focusOptions[optionIndex];

  // ===== 5. кнопка =====
  if (joyButton == LOW && lastButton == HIGH) {
    pressStart = now;  pressMode = mode;  longDone = false;
    if (mode == IDLE) {
      mode = FOCUS; timeLeft = focusLength; paused = false;
      beep(1, 300);  waveArm(1);                          // старт 👋
    } else if (mode == FOCUS) {
      paused = !paused; beep(1, 80);
    } else if (mode == BREAK_TIME) {
      mode = IDLE; timeLeft = 0; beep(1, 80);
    }
  }
  if (joyButton == LOW && !longDone && pressMode == FOCUS && now - pressStart >= 2000) {
    mode = IDLE;  timeLeft = 0;  paused = false;  longDone = true;
    beep(1, 600);                                          // скасовано
  }
  lastButton = joyButton;

  // ===== 6. таймер =====
  if (mode == FOCUS && !paused && !isAway) {
    if (timeLeft > passed) timeLeft -= passed;
    else {
      mode = BREAK_TIME; timeLeft = breakLength;
      beep(3, 150);  waveArm(3);                           // перерва! 🎉
    }
  } else if (mode == BREAK_TIME) {
    if (timeLeft > passed) timeLeft -= passed;
    else {
      mode = IDLE; timeLeft = 0;
      beep(2, 400);  waveArm(1);                           // перерва скінчилась
    }
  }

  // ===== 7. попередження =====
  bool focusing = (mode == FOCUS && !paused);
  if (focusing && isAway && !wasAway) beep(2, 100);        // пішла
  wasAway = isAway;
  if (focusing && !isAway && tooDark && !wasDark) {
    beep(1, 500);  shakeHead(3);                           // темно: "ні-ні" 🙅
  }
  wasDark = tooDark;

  // ===== 8. RGB LED =====
  bool blink = (now / 250) % 2;
  if (mode == IDLE) {
    if (now - changedTime < 300) setColor(LOW, LOW, HIGH);
    else setColor(LOW, LOW, LOW);
  } else if (mode == FOCUS) {
    if (paused)       setColor(HIGH, LOW, HIGH);   // фіолетовий = пауза
    else if (isAway)  setColor(LOW, LOW, blink);   // синій мигає = пішла
    else if (tooDark) setColor(HIGH, LOW, LOW);    // червоний = темно
    else              setColor(LOW, LOW, HIGH);    // синій = фокус
  } else if (mode == BREAK_TIME) {
    setColor(LOW, HIGH, LOW);                      // зелений = перерва
  }

  // ===== 9. рухи + звук =====
  updateBuzzer(now);
  updateArm(now);
  updateHead(now, focusing && isAway);             // озирається, коли тебе нема

  // ===== 10. OLED =====
  if (oledOk && now - lastDraw >= 100) {
    lastDraw = now;
    drawFace(now);
  }

  // ===== 11. дані для Node-RED (JSON) =====
  if (now - lastPrint >= 500) {
    lastPrint = now;
    Serial.print(F("{\"mode\":\""));
    if (mode == IDLE) Serial.print(F("IDLE"));
    else if (mode == FOCUS) Serial.print(paused ? F("PAUSE") : F("FOCUS"));
    else Serial.print(F("BREAK"));
    Serial.print(F("\",\"left\":"));    Serial.print((mode == IDLE ? focusLength : timeLeft) / 1000);
    Serial.print(F(",\"focusMin\":"));  Serial.print(focusLength / 60000);
    Serial.print(F(",\"dist\":"));      Serial.print(distance);
    Serial.print(F(",\"light\":"));     Serial.print(lightValue);
    Serial.print(F(",\"away\":"));      Serial.print(isAway ? 1 : 0);
    Serial.print(F(",\"dark\":"));      Serial.print(tooDark ? 1 : 0);
    Serial.print(F(",\"desk\":"));      Serial.print(deskDistance);
    Serial.print(F(",\"darkTh\":"));    Serial.print(darkThreshold);
    Serial.println(F("}"));
  }

  delay(50);
}