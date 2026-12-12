// ===== Servo test: arm + neck =====
#include <Servo.h>

Servo armServo;    // arm
Servo neckServo;   // neck (turns the head)

void setup() {
  Serial.begin(9600);
  armServo.attach(7);
  neckServo.attach(8);

  // move both servos to the center
  armServo.write(90);
  neckServo.write(90);
  delay(1000);
}

void loop() {
  // arm waves 3 times
  Serial.println("Arm: waving");
  for (int i = 0; i < 3; i++) {
    armServo.write(40);  delay(300);
    armServo.write(140); delay(300);
  }
  armServo.write(90);
  delay(1000);

  // head looks left -> right -> center
  Serial.println("Neck: left");
  neckServo.write(50);   delay(800);
  Serial.println("Neck: right");
  neckServo.write(130);  delay(800);
  Serial.println("Neck: center");
  neckServo.write(90);   delay(1500);
}