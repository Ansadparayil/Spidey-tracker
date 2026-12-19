#include "sensors.h"
#include <Arduino.h>
#include <Wire.h>
#include "../config.h"

static const uint8_t TOUCH = 0x38, IMU = 0x6B;
static bool imuOk = false;

static bool writeReg(uint8_t chip, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}
static bool readRegs(uint8_t chip, uint8_t reg, uint8_t* out, int n) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)chip, n) != n) return false;
  for (int i = 0; i < n; i++) out[i] = Wire.read();
  return true;
}

void sensorsBegin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 300000);
  Wire.setTimeOut(20);
  Serial.printf("Touch: %s\n", writeReg(TOUCH, 0x00, 0x00) ? "ok" : "NOT FOUND");

  uint8_t id = 0;
  imuOk = readRegs(IMU, 0x00, &id, 1) && id == 0x05
       && writeReg(IMU, 0x08, 0x00)    // everything off while we set up
       && writeReg(IMU, 0x02, 0x40)    // let us read several registers in one go
       && writeReg(IMU, 0x03, 0x26)    // accelerometer: +-8 g, 125 readings a second
       && writeReg(IMU, 0x08, 0x01);   // accelerometer on
  Serial.printf("Motion: %s (id 0x%02X)\n", imuOk ? "ok" : "NOT FOUND", id);
}

bool touchRead(int& x, int& y) {
  static bool was = false;
  static int lx = 0, ly = 0;
  uint8_t d[5];
  // The chip sometimes misses a request: try twice, then assume nothing changed.
  if (readRegs(TOUCH, 0x02, d, 5) || readRegs(TOUCH, 0x02, d, 5)) {
    was = (d[0] & 0x0F) > 0;
    if (was) {
      int px = constrain(((d[1] & 0x0F) << 8 | d[2]) / 2, 0, CANVAS - 1);
      int py = constrain(((d[3] & 0x0F) << 8 | d[4]) / 2, 0, CANVAS - 1);
#if SCREEN_ROTATION == 90
      lx = py; ly = CANVAS - 1 - px;
#elif SCREEN_ROTATION == 180
      lx = CANVAS - 1 - px; ly = CANVAS - 1 - py;
#elif SCREEN_ROTATION == 270
      lx = CANVAS - 1 - py; ly = px;
#else
      lx = px; ly = py;
#endif
    }
  }
  x = lx; y = ly;
  return was;
}

bool accelRead(float& ax, float& ay, float& az) {
  uint8_t d[6];
  if (!imuOk || !readRegs(IMU, 0x35, d, 6)) return false;
  ax = (int16_t)(d[1] << 8 | d[0]) / 4096.0f;      // 8 g range = 4096 counts per g
  ay = (int16_t)(d[3] << 8 | d[2]) / 4096.0f;
  az = (int16_t)(d[5] << 8 | d[4]) / 4096.0f;
  return true;
}
