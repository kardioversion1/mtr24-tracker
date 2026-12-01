#pragma once
// User settings, edited in the on-screen menu and saved to flash (main.cpp handles saving).
// New fields are only ever ADDED AT THE END so older saved settings still load.
#include <stdint.h>

enum class ScanMode : uint8_t { Pulse = 0, Sweep = 1 };

struct Settings {
  uint8_t theme   = 0;   // index into the style list
  uint8_t color   = 0;   // colour variant within the style
  uint8_t scan    = 0;   // ScanMode
  uint8_t range   = 2;   // index into RANGE_M
  uint8_t volume  = 7;   // 0..10
  uint8_t muted   = 0;
  uint8_t bright  = 8;   // 1..10
  uint8_t mirror  = 0;
  uint8_t version = 3;   // 2 = v0.3.x layout (fields above only); 3 adds the radar fields below
  // --- v3 (radar page)
  uint8_t filter  = 1;   // ghost filter: 0 OFF, 1 LOW, 2 MED, 3 HIGH
  uint8_t single  = 0;   // 0 = multi-target (up to 3), 1 = single-target (fewer ghosts)
  uint8_t ghostN  = 0;   // learned ghost spots
  int16_t ghostX[4] = {0, 0, 0, 0};
  int16_t ghostY[4] = {0, 0, 0, 0};
};

static const float RANGE_M[] = {3.0f, 4.5f, 6.0f};
static const int   RANGE_COUNT = 3;

inline float rangeMm(const Settings& s) { return RANGE_M[s.range % RANGE_COUNT] * 1000.0f; }
inline ScanMode scanMode(const Settings& s) { return (ScanMode)(s.scan & 1); }
