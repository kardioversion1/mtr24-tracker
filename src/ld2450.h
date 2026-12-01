#pragma once
// HLK-LD2450 report-frame parser. Plain C++ (no Arduino headers) so it can be unit-tested on a PC.
//
// Report frame, 30 bytes:
//   AA FF 03 00 | target1 (8) | target2 (8) | target3 (8) | 55 CC
// Each target: x int16, y int16, speed int16, resolution uint16, little-endian.
// x / y / speed use sign-magnitude with an inverted sign bit:
//   top bit set   -> positive, value = raw & 0x7FFF
//   top bit clear -> negative, value = -raw
// An all-zero target slot means "no target".

#include <stdint.h>
#include <stddef.h>

struct RadarTarget {
  int16_t x_mm;       // lateral, + = right of sensor (before mirroring)
  int16_t y_mm;       // forward range
  int16_t speed_cms;  // radial speed, sign per sensor convention
  bool    valid;
};

struct RadarFrame {
  RadarTarget t[3];
};

class LD2450Parser {
public:
  // Feed one byte. Returns true when a complete, valid frame has been decoded into `out`.
  bool feed(uint8_t b, RadarFrame& out);

  static int16_t decodeSigned(uint16_t raw);

private:
  uint8_t buf_[30];
  size_t  idx_ = 0;
};

// Command frames to switch tracking mode. Each must be wrapped in enable/end config,
// or the module ignores it. Send these bytes in order, ~50 ms apart.
extern const uint8_t LD2450_CMD_ENABLE_CFG[14];
extern const uint8_t LD2450_CMD_MULTI_TARGET[12];
extern const uint8_t LD2450_CMD_SINGLE_TARGET[12];
extern const uint8_t LD2450_CMD_END_CFG[12];
