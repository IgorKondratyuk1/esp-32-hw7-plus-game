#include <Arduino.h>
#include <stdlib.h>
#include <Wire.h>
#include <MPU6050_light.h>
#include <U8g2lib.h>

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
MPU6050 mpu(Wire);

float filteredAngelX = 0;
float filteredAngelY = 0;
const float alpha = 0.4;

const int circleRadius = 3;
const int circleCenterX = 64;
const int circleCenterY = 32;

const int rectangleStartX = 44;
const int rectangleStartY = 10;
const int rectangleWidth = 38;
const int rectangleHeight = 38;

// Timer
hw_timer_t *timer = nullptr;
volatile unsigned long secondsPassed = 0;
volatile bool tick = false;

int lastRandFunctStartTime = 0;

void IRAM_ATTR onTimer()
{
  secondsPassed++;
  tick = true;
}

void endGame() {
  int const endGameTime = secondsPassed;
  u8g2.clearBuffer();

  u8g2.setCursor(32, 28); 
  u8g2.print("You lose...");

  u8g2.setCursor(32, 37);
  u8g2.printf("Your time: %d", endGameTime);
  u8g2.sendBuffer();

  delay(5000);
  secondsPassed = 0;
}

void checkCirclePosition(int circleX, int circleY) {
  int minX = circleX - circleRadius; // left x
  int maxX = circleX + circleRadius; // right x

  int minY = circleY - circleRadius; // up y
  int maxY = circleY + circleRadius; // down y

  if (minX <= rectangleStartX) {
    Serial.println("Touch vertical left");
    endGame();
  }

  if (maxX >= rectangleStartX + rectangleWidth) {
    Serial.println("Touch vertical right");
    endGame();
  }

  if (minY <= rectangleStartY) {
    Serial.println("Touch horizontal up");
    endGame();
  }

  if (maxY >= rectangleStartY + rectangleHeight) {
    Serial.println("Touch horizontal down");
    endGame();
  }
}

// Чим ближче до центру, тим більший коефіцієнт згладжування (0.0 - 1.0)
float smoothFactor(int x, int y, int centerX, int centerY) {
    float dx = x - centerX;
    float dy = y - centerY;

    float dist = sqrt(dx*dx + dy*dy);  // відстань до центру
    float maxDist = sqrt(centerX*centerX + centerY*centerY);

    // нормалізована відстань 0..1
    float t = dist / maxDist;

    // Smoothstep — дуже м’яка крива згладження
    float smooth = 1.0f - (t * t * (3 - 2 * t));

    return smooth;  
}

// Гладкий випадковий зсув
int smoothRandomUpdate(int current, int min, int max, float smooth) {
    int rnd = min + rand() % (max - min + 1);

    // LERP: чим більше smooth → тим менший вплив random
    return current * smooth + rnd * (1.0f - smooth);
}

// TODO: smooth by x coordinate
int randCircleXPosition(int x, int y) {
  float s = smoothFactor(x, y, circleCenterX, circleCenterY);
  return smoothRandomUpdate(x, -5, 5, s);
}

// TODO: smooth by y coordinate
int randCircleYPosition(int x, int y) {
  float s = smoothFactor(x, y, circleCenterX, circleCenterY);
  return smoothRandomUpdate(y, -5, 5, s);
}

void setup()
{
  bool status = 0;
  Serial.begin(115200);
  Wire.begin();

  status = u8g2.begin();
  if (!status) {
    Serial.println("Failed u8g2 start");
    while (1) {};
  }

  status = mpu.begin();

  if (status != 0) {
    Serial.println("Failed mpu start");
    while (1) {};
  }
  mpu.calcOffsets(true, true);

  // Timer
  // Таймер 0, подільник 80 (1 такт = 1 мікросекунда)
  timer = timerBegin(0, 80, true);

  // Прив’язати функцію до переривання
  timerAttachInterrupt(timer, &onTimer, true);

  // Налаштувати період у 1 000 000 мкс = 1 секунда
  timerAlarmWrite(timer, 1000000, true);

  // Увімкнути таймер
  timerAlarmEnable(timer);
}

void loop()
{
  mpu.update();
  float rawAngelX = mpu.getAccAngleX();
  float rawAngelY = mpu.getAccAngleY();

  // Serial.printf("X: %f, Y: %f\n", rawAngelX, rawAngelY);

  filteredAngelX = alpha * rawAngelX + (1 - alpha) * filteredAngelX;
  filteredAngelY = alpha * rawAngelY + (1 - alpha) * filteredAngelY;

  int circleX = map(filteredAngelX, -90, 90, 128, 0);
  int circleY = map(filteredAngelY, -90, 90, 0, 64);

  if (secondsPassed % 5 == 0 && lastRandFunctStartTime != secondsPassed) {
    Serial.println("Random time");
    circleX = randCircleXPosition(circleX, circleY);
    circleY = randCircleYPosition(circleX, circleY);
    lastRandFunctStartTime = secondsPassed;
  }

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB08_tr);
  u8g2.drawFrame(rectangleStartX, rectangleStartY, rectangleWidth, rectangleHeight);

  u8g2.drawCircle(circleX, circleY, 3, U8G2_DRAW_ALL);

  u8g2.setCursor(0, 64);
  u8g2.printf("X: %.2f, Y: %.2f", filteredAngelX, filteredAngelY);

  u8g2.setCursor(0, 8);
  u8g2.printf("Timer: %d s", secondsPassed);
  u8g2.sendBuffer();

  checkCirclePosition(circleX, circleY);
  delay(100);
}