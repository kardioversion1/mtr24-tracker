#pragma once
// FT6336U capacitive touch, read directly over the shared I2C bus (Wire must already be started).
#include <stdint.h>

class Touch {
public:
  bool begin(int screenW, int screenH);
  // Call every frame. Returns true once per new touch (finger-down edge), with screen coords.
  bool tapped(int& x, int& y);
  bool ok() const { return ok_; }

private:
  bool ok_ = false, wasDown_ = false;
  int W_ = 480, H_ = 320;
  uint32_t lastTap_ = 0;
  bool readRaw(int& rx, int& ry);
};
