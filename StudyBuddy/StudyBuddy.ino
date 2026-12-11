// ===== Study Buddy v1: RGB LED + buzzer =====

// ----- піни -----
int trigPin = 9;  int echoPin = 10;
int bluePin = 3;  int greenPin = 5;  int redPin = 6;
int buzzerPin = 4;
int ldrPin = A0;  int joyXPin = A1;  int joyYPin = A2;  int joyButtonPin = 2;

// ----- налаштування -----
int deskDistance = 90;                 // ближче за 90 см = ти за столом
unsigned long graceTime = 15000;       // 15 с без тебе = "пішла"
unsigned long breakLength = 20000;     // ТЕСТ: перерва 20 с (потім 5*60000UL)
int darkThreshold = 600;               // нижче 600 = темно
unsigned long darkGrace = 5000;        // темно 5 с = попередження
unsigned long focusOptions[] = {60000UL, 15 * 60000UL, 25 * 60000UL, 45 * 60000UL};
int optionIndex = 0;
unsigned long focusLength = 60000UL;

// ----- режими -----
const int IDLE = 0;  const int FOCUS = 1;  const int BREAK_TIME = 2;
int mode = IDLE;
bool paused = false;
unsigned long timeLeft = 0;

// ----- допоміжні змінні -----
unsigned long lastLoop = 0;  int lastButton = HIGH;
bool joyCentered = true;     unsigned long changedTime = 0;
unsigned long lastSeenTime = 0;    bool isAway = false;  bool wasAway = false;
unsigned long lastBrightTime = 0;  bool tooDark = false; bool wasDark = false;
unsigned long lastPrint = 0;
long duration; int distance; int lightValue; int joyX; int joyY; int joyButton;

// ----- пищалка (не зупиняє програму) -----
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

void setColor(int r, int g, int b) {
  digitalWrite(redPin, r);  digitalWrite(greenPin, g);  digitalWrite(bluePin, b);
}

void setup() {
  Serial.begin(9600);
  pinMode(trigPin, OUTPUT);  pinMode(echoPin, INPUT);
  pinMode(redPin, OUTPUT);   pinMode(greenPin, OUTPUT);  pinMode(bluePin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(joyButtonPin, INPUT_PULLUP);
  beep(2, 100);   // привітання "біп-біп"
}

void loop() {
  unsigned long now = millis();
  unsigned long passed = now - lastLoop;
  lastLoop = now;

  // ===== 1. читаємо датчики =====
  digitalWrite(trigPin, LOW);  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  duration = pulseIn(echoPin, HIGH, 30000);
  distance = duration * 0.034 / 2;
  lightValue = analogRead(ldrPin);
  joyX = analogRead(joyXPin);
  joyY = analogRead(joyYPin);
  joyButton = digitalRead(joyButtonPin);

  // ===== 2. ти за столом? =====
  if (distance > 0 && distance <= deskDistance) lastSeenTime = now;
  isAway = (now - lastSeenTime > graceTime);

  // ===== 3. достатньо світла? =====
  if (lightValue >= darkThreshold) lastBrightTime = now;
  tooDark = (now - lastBrightTime > darkGrace);

  // ===== 4. джойстик вгору/вниз = вибір часу (тільки в IDLE) =====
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

  // ===== 5. кнопка джойстика =====
  if (joyButton == LOW && lastButton == HIGH) {
    if (mode == IDLE) {                 // старт фокусу
      mode = FOCUS; timeLeft = focusLength; paused = false; beep(1, 300);
    } else if (mode == FOCUS) {         // пауза / продовжити
      paused = !paused; beep(1, 80);
    } else if (mode == BREAK_TIME) {    // пропустити перерву
      mode = IDLE; timeLeft = 0; beep(1, 80);
    }
  }
  lastButton = joyButton;

  // ===== 6. таймер =====
  if (mode == FOCUS && !paused && !isAway) {
    if (timeLeft > passed) timeLeft -= passed;
    else { mode = BREAK_TIME; timeLeft = breakLength; beep(3, 150); }   // фокус закінчився
  } else if (mode == BREAK_TIME) {
    if (timeLeft > passed) timeLeft -= passed;
    else { mode = IDLE; timeLeft = 0; beep(2, 400); }                   // перерва закінчилась
  }

  // ===== 7. попередження (пищить ОДИН раз) =====
  bool focusing = (mode == FOCUS && !paused);
  if (focusing && isAway && !wasAway) beep(2, 100);               // пішла
  wasAway = isAway;
  if (focusing && !isAway && tooDark && !wasDark) beep(1, 500);   // темно
  wasDark = tooDark;

  // ===== 8. RGB LED =====
  bool blink = (now / 250) % 2;
  if (mode == IDLE) {
    if (now - changedTime < 300) setColor(LOW, LOW, HIGH);   // блимнув синім = змінила час
    else setColor(LOW, LOW, LOW);
  } else if (mode == FOCUS) {
    if (paused)       setColor(HIGH, LOW, HIGH);   // фіолетовий = пауза
    else if (isAway)  setColor(LOW, LOW, blink);   // синій мигає = пішла
    else if (tooDark) setColor(HIGH, LOW, LOW);    // червоний = темно
    else              setColor(LOW, LOW, HIGH);    // синій = фокус
  } else if (mode == BREAK_TIME) {
    setColor(LOW, HIGH, LOW);                      // зелений = перерва
  }

  updateBuzzer(now);

  // ===== 9. Serial Monitor (раз на пів секунди) =====
  if (now - lastPrint >= 500) {
    lastPrint = now;
    unsigned long shown = (mode == IDLE) ? focusLength : timeLeft;
    unsigned long secs = shown / 1000;
    Serial.print("Mode: ");
    if (mode == IDLE) Serial.print("IDLE");
    else if (mode == FOCUS) Serial.print(paused ? "PAUSE" : "FOCUS");
    else Serial.print("BREAK");
    Serial.print(" | Time: "); Serial.print(secs / 60); Serial.print(":");
    if (secs % 60 < 10) Serial.print("0");
    Serial.print(secs % 60);
    Serial.print(" | Dist: "); Serial.print(distance);
    Serial.print(" | Light: "); Serial.print(lightValue);
    if (tooDark) Serial.print(" (DARK)");
    Serial.println(isAway ? " | AWAY" : " | AT DESK");
  }

  delay(50);
}