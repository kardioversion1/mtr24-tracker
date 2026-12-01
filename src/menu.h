#pragma once
// On-screen settings menu, two pages (tap the DISPLAY / RADAR tabs in the title bar).
// Touch: tap < or > on a row (or tap the value to step forward).
// BOOT button fallback: short press = next row, hold 0.6-2 s = change value, hold >2 s = close.
#include "theme.h"
#include "settings.h"

enum class MenuAction : uint8_t { None, Changed, Close, LearnGhosts, ClearGhosts };

class Menu {
public:
  enum Item : uint8_t {
    STYLE, COLOR, SCAN, VOLUME, SOUND, BRIGHT,      // page 0: DISPLAY
    RANGE, FILTER, TARGETS, GHOSTS, MIRROR,         // page 1: RADAR
    NITEMS
  };
  static const int ROWS = 6;          // rows per page (row height is the same on both pages)
  static const int PAGE1 = RANGE;     // first item of the RADAR page

  // Set by main.cpp so the GHOSTS row can show progress: seconds left while learning, else -1.
  int learnLeft = -1;

  bool isOpen() const { return open_; }
  void open()  { open_ = true; sel_ = 0; }
  void close() { open_ = false; }

  MenuAction tap(int x, int y, Settings& s, int W, int H);
  MenuAction nextRow() { sel_ = (sel_ + 1) % NITEMS; return MenuAction::None; }
  MenuAction stepSelected(Settings& s) { return change(s, sel_, +1); }

  void draw(Canvas& c, const Settings& s, const Theme& th, uint32_t now);

private:
  bool open_ = false;
  int  sel_ = 0;
  int  page() const { return sel_ >= PAGE1 ? 1 : 0; }
  MenuAction change(Settings& s, int item, int dir);
};
