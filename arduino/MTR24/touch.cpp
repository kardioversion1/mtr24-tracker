#include "touch.h"
#include <Arduino.h>
#include <Wire.h>
#include "config.h"

bool Touch::begin(int screenW, int screenH) {
  W_ = screenW; H_ = screenH;
#if !TOUCH_ENABLED
  return false;
#else
  pinMode(TOUCH_INT, INPUT_PULLUP);
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);  delay(10);
  digitalWrite(TOUCH_RST, HIGH); delay(300);
  Wire.beginTransmission(TOUCH_ADDR);
  ok_ = Wire.endTransmission() == 0;
  if (ok_) {
    Wire.beginTransmission(TOUCH_ADDR);   // G_MODE = polling: INT held low while touched
    Wire.write(0xA4); Wire.write(0x00);
    Wire.endTransmission();
  }
  Serial.printf("touch: FT6336U %s\n", ok_ ? "found" : "not found (BOOT button still works)");
  return ok_;
#endif
}

bool Touch::readRaw(int& rx, int& ry) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x02);                                   // TD_STATUS, then P1 XH XL YH YL
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TOUCH_ADDR, 5) != 5) return false;
  uint8_t b[5];
  for (int i = 0; i < 5; i++) b[i] = Wire.read();
  int n = b[0] & 0x0F;
  if (n == 0 || n > 2) return false;
  rx = ((b[1] & 0x0F) << 8) | b[2];
  ry = ((b[3] & 0x0F) << 8) | b[4];
  return true;
}

bool Touch::tapped(int& x, int& y) {
  if (!ok_) return false;
  int rx, ry;
  bool down = (digitalRead(TOUCH_INT) == LOW) && readRaw(rx, ry);
  bool edge = down && !wasDown_;
  wasDown_ = down;
  if (!edge) return false;
  uint32_t now = millis();
  if (now - lastTap_ < 180) return false;            // debounce
  lastTap_ = now;

  // Native panel is portrait (short side = X). Map onto the rotated landscape screen.
  int nx = rx, ny = ry;
#if TOUCH_SWAP_XY
  nx = ry; ny = rx;
#endif
#if TOUCH_INVERT_X
  nx = W_ - 1 - nx;
#endif
#if TOUCH_INVERT_Y
  ny = H_ - 1 - ny;
#endif
  x = constrain(nx, 0, W_ - 1);
  y = constrain(ny, 0, H_ - 1);
  Serial.printf("touch: raw %d,%d -> screen %d,%d\n", rx, ry, x, y);
  return true;
}
