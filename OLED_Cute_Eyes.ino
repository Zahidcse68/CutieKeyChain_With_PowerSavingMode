
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

#include <WiFi.h>
#include "esp_wifi.h"
#include "esp_bt.h"
#include "esp_sleep.h"
#include "esp_timer.h"

// ========================================
// ESP32-C3 SUPER MINI
// ========================================

#define SDA_PIN 6
#define SCL_PIN 4

#define OLED_ADDRESS 0x3D

#define FRAME_TIME_US 33333

// ========================================
// SH1106 OLED 1.3 INCH
// ========================================

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(
  U8G2_R0,
  U8X8_PIN_NONE
);

// ========================================
// EYE MODES
// ========================================

enum EyeMode {
  HUMAN,
  ROBOT
};

enum Face {
  NORMAL,
  HAPPY,
  ANGRY,
  SLEEPY,
  SURPRISED,
  CURIOUS,
  SAD
};

EyeMode currentMode = HUMAN;
Face currentFace = NORMAL;

// ========================================
// DISPLAY SETTINGS
// ========================================

#define LEFT_X 13
#define RIGHT_X 72

#define EYE_Y 10
#define EYE_W 43
#define EYE_H 43

// ========================================
// ANIMATION VARIABLES
// ========================================

float pupilX = 0;
float pupilY = 0;

float targetX = 0;
float targetY = 0;

float blinkAmount = 0;

bool blinking = false;
bool closing = true;

unsigned long lastBlink = 0;
unsigned long nextBlink = 3000;

unsigned long lastLook = 0;
unsigned long lastFace = 0;
unsigned long lastMode = 0;

const float SMOOTHING = 0.16;

// ========================================
// DISABLE WIFI AND BLUETOOTH
// ========================================

void disableWireless() {

  // Wi-Fi OFF
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  esp_wifi_stop();

  // Bluetooth OFF
  btStop();

  // Release Bluetooth memory
  esp_bt_controller_mem_release(
    ESP_BT_MODE_BTDM
  );
}

// ========================================
// HUMAN EYE
// ========================================

void drawHumanEye(
  int x,
  float px,
  float py,
  int blink
) {

  int h = constrain(EYE_H - blink, 2, EYE_H);

  int y = EYE_Y + (EYE_H - h) / 2;

  oled.drawRBox(x, y, EYE_W, h, 12);

  oled.setDrawColor(0);

  oled.drawRBox(
    x + 3,
    y + 3,
    EYE_W - 6,
    max(1, h - 6),
    9
  );

  oled.setDrawColor(1);

  if (h < 15) return;

  int cx = x + 21 + (int)px;
  int cy = y + h / 2 + (int)py;

  cx = constrain(cx, x + 14, x + 29);
  cy = constrain(cy, y + 13, y + h - 13);

  // Iris
  oled.drawDisc(cx, cy, 10);

  // Pupil
  oled.setDrawColor(0);
  oled.drawDisc(cx, cy, 6);
  oled.setDrawColor(1);

  // Eye reflection
  oled.drawDisc(cx - 3, cy - 4, 2);

  // Expressions
  if (currentFace == HAPPY) {
    oled.drawLine(x + 3, y + 5, x + 15, y + 1);
  }

  if (currentFace == ANGRY) {
    oled.drawLine(x + 2, y + 2, x + 18, y + 9);
  }

  if (currentFace == SAD) {
    oled.drawLine(x + 2, y + 8, x + 15, y + 2);
  }
}

// ========================================
// ROBOT EYE
// ========================================

void drawRobotEye(
  int x,
  float px,
  float py,
  int blink
) {

  int h = constrain(EYE_H - blink, 2, EYE_H);

  int y = EYE_Y + (EYE_H - h) / 2;

  oled.drawRFrame(x, y, EYE_W, h, 6);

  oled.drawRFrame(
    x + 3,
    y + 3,
    EYE_W - 6,
    max(1, h - 6),
    4
  );

  if (h < 15) return;

  int cx = x + 21 + (int)px;
  int cy = y + h / 2 + (int)py;

  cx = constrain(cx, x + 12, x + 31);
  cy = constrain(cy, y + 12, y + h - 12);

  // Digital pupil
  oled.drawDisc(cx, cy, 8);

  oled.setDrawColor(0);
  oled.drawDisc(cx, cy, 3);
  oled.setDrawColor(1);

  // Digital indicators
  oled.drawPixel(x + 6, y + 7);
  oled.drawPixel(x + EYE_W - 7, y + 7);

  if (currentFace == ANGRY) {
    oled.drawLine(x + 3, y + 3, x + 18, y + 9);
  }
}

// ========================================
// RENDER EYES
// ========================================

void renderEyes() {

  oled.clearBuffer();

  int b = (int)blinkAmount;

  if (currentFace == SLEEPY) {
    b = max(b, 13);
  }

  float leftY = pupilY;
  float rightY = pupilY;

  if (currentFace == CURIOUS) {
    leftY -= 3;
    rightY += 2;
  }

  if (currentFace == SURPRISED) {
    leftY -= 2;
    rightY -= 2;
  }

  if (currentMode == HUMAN) {

    drawHumanEye(LEFT_X, pupilX, leftY, b);
    drawHumanEye(RIGHT_X, pupilX, rightY, b);

  } else {

    drawRobotEye(LEFT_X, pupilX, leftY, b);
    drawRobotEye(RIGHT_X, pupilX, rightY, b);

  }

  oled.sendBuffer();
}

// ========================================
// BLINK ANIMATION
// ========================================

void updateBlink(unsigned long now) {

  if (!blinking) {

    if (now - lastBlink >= nextBlink) {
      blinking = true;
      closing = true;
    }

    return;
  }

  if (closing) {

    blinkAmount += 12;

    if (blinkAmount >= EYE_H) {
      blinkAmount = EYE_H;
      closing = false;
    }

  } else {

    blinkAmount -= 12;

    if (blinkAmount <= 0) {

      blinkAmount = 0;
      blinking = false;

      lastBlink = now;
      nextBlink = random(2500, 5500);

      // Occasional double blink
      if (random(0, 6) == 0) {
        nextBlink = 250;
      }
    }
  }
}

// ========================================
// PUPIL MOVEMENT
// ========================================

void updateGaze(unsigned long now) {

  if (now - lastLook > 1400) {

    targetX = random(-9, 10);
    targetY = random(-5, 6);

    lastLook = now;
  }

  pupilX += (targetX - pupilX) * SMOOTHING;
  pupilY += (targetY - pupilY) * SMOOTHING;
}

// ========================================
// EXPRESSIONS
// ========================================

void updateExpression(unsigned long now) {

  if (now - lastFace > 8500) {

    currentFace = (Face)random(0, 7);

    lastFace = now;
  }
}

// ========================================
// HUMAN / ROBOT MODE
// ========================================

void updateMode(unsigned long now) {

  if (now - lastMode > 20000) {

    currentMode =
      (currentMode == HUMAN) ? ROBOT : HUMAN;

    currentFace = NORMAL;

    targetX = 0;
    targetY = 0;

    lastMode = now;
  }
}

// ========================================
// LIGHT SLEEP POWER MANAGEMENT
// ========================================

void sleepUntilNextFrame(uint64_t frameStart) {

  uint64_t elapsed =
    esp_timer_get_time() - frameStart;

  if (elapsed >= FRAME_TIME_US) return;

  uint64_t remaining =
    FRAME_TIME_US - elapsed;

  if (remaining > 2000) {

    esp_sleep_enable_timer_wakeup(remaining);

    esp_light_sleep_start();

    esp_sleep_disable_wakeup_source(
      ESP_SLEEP_WAKEUP_TIMER
    );
  }
}

// ========================================
// SETUP
// ========================================

void setup() {

  // Disable wireless
  disableWireless();

  // CPU frequency
  setCpuFrequencyMhz(80);

  // I2C
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  // OLED address
  oled.setI2CAddress(OLED_ADDRESS * 2);

  // OLED initialization
  oled.begin();
  oled.setContrast(100);

  // Random animation
  randomSeed(esp_random());

  unsigned long now = millis();

  lastBlink = now;
  lastLook = now;
  lastFace = now;
  lastMode = now;

  nextBlink = 1500;

  renderEyes();
}

// ========================================
// MAIN LOOP - 30 FPS
// ========================================

void loop() {

  uint64_t frameStart = esp_timer_get_time();

  unsigned long now = millis();

  updateBlink(now);
  updateGaze(now);
  updateExpression(now);
  updateMode(now);

  renderEyes();

  // Light sleep until next frame
  sleepUntilNextFrame(frameStart);
}
