#pragma once
// A visual style. Each style draws a complete frame into the off-screen canvas.
#include "gfx.h"
#include "scan.h"
#include "synth.h"

struct FrameCtx {
  const Tracker*    tr;
  const ScanEngine* scan;
  uint32_t now;
  uint32_t dt;            // ms since previous frame
  float    range_mm;
  bool     linked;        // radar talking
  bool     demo;
  bool     muted;
  int      battery;       // %, -1 unknown
};

// Things a style can ask for (sounds, LED). Set by main; may be null on PC previews.
struct ThemeEvents {
  void (*sound)(Fx fx, float a, float b) = nullptr;
};

class Theme {
public:
  virtual ~Theme() {}
  virtual const char* name() const = 0;
  virtual int         colorCount() const = 0;
  virtual const char* colorName(int i) const = 0;
  virtual void        setColor(int i) = 0;
  virtual const Palette& palette() const = 0;
  virtual SoundStyle  soundStyle() const = 0;
  virtual void        draw(Canvas& c, const FrameCtx& f) = 0;
  ThemeEvents events;

protected:
  void sound(Fx fx, float a = 0, float b = 0) { if (events.sound) events.sound(fx, a, b); }
  // UI scale relative to the 480x320 design (0.667 on the 2.8" board).
  static float S(const Canvas& c) { return c.width() / 480.0f; }
};

// Defined in themes.cpp
int    themeCount();
Theme* themeAt(int i);
