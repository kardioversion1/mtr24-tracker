#include "menu.h"
#include <stdio.h>

using namespace gfx;

namespace {
struct Geo {
  float s; int W, H, titleH, top, rowH, doneX, doneY, doneW, doneH, decX0, decX1, valX0, valX1, incX0, incX1;
  int tabX[2], tabW[2], tabY, tabH;
};
Geo geo(int W, int H) {
  Geo g;
  g.s = W / 480.0f; g.W = W; g.H = H;
  g.titleH = (int)(42 * g.s);
  g.top = g.titleH + 2;
  g.rowH = (H - g.top) / Menu::ROWS;
  g.doneW = (int)(96 * g.s); g.doneH = (int)(30 * g.s);
  g.doneX = W - g.doneW - (int)(8 * g.s); g.doneY = (int)(6 * g.s);
  g.tabY = g.doneY; g.tabH = g.doneH;
  g.tabX[0] = (int)(8 * g.s);  g.tabW[0] = (int)(128 * g.s);
  g.tabX[1] = g.tabX[0] + g.tabW[0] + (int)(8 * g.s); g.tabW[1] = (int)(110 * g.s);
  g.decX0 = (int)(190 * g.s); g.decX1 = (int)(248 * g.s);
  g.valX0 = g.decX1 + (int)(6 * g.s); g.incX1 = W - (int)(8 * g.s);
  g.incX0 = g.incX1 - (int)(58 * g.s); g.valX1 = g.incX0 - (int)(6 * g.s);
  return g;
}
const char* LABELS[] = {"STYLE", "COLOR", "SCAN", "VOLUME", "SOUND", "BRIGHTNESS",
                        "RANGE", "GHOST FILTER", "TARGETS", "GHOST SPOTS", "MIRROR L/R"};
const char* FILTER_NAMES[] = {"OFF", "LOW", "MED", "HIGH"};
const char* TABS[] = {"DISPLAY", "RADAR"};
}

MenuAction Menu::change(Settings& s, int item, int dir) {
  switch (item) {
    case STYLE:   s.theme = (s.theme + dir + themeCount()) % themeCount(); s.color = 0; break;
    case COLOR: { int n = themeAt(s.theme)->colorCount(); s.color = (s.color + dir + n) % n; break; }
    case SCAN:    s.scan ^= 1; break;
    case VOLUME: { int v = s.volume + dir; s.volume = v < 0 ? 0 : (v > 10 ? 10 : v); break; }
    case SOUND:   s.muted ^= 1; break;
    case BRIGHT: { int v = s.bright + dir; s.bright = v < 1 ? 1 : (v > 10 ? 10 : v); break; }
    case RANGE:   s.range = (s.range + dir + RANGE_COUNT) % RANGE_COUNT; break;
    case FILTER: { int v = s.filter + dir; s.filter = v < 0 ? 0 : (v > 3 ? 3 : v); break; }
    case TARGETS: s.single ^= 1; break;
    case GHOSTS:  return dir > 0 ? MenuAction::LearnGhosts : MenuAction::ClearGhosts;
    case MIRROR:  s.mirror ^= 1; break;
  }
  return MenuAction::Changed;
}

MenuAction Menu::tap(int x, int y, Settings& s, int W, int H) {
  Geo g = geo(W, H);
  if (x >= g.doneX - 10 && y <= g.doneY + g.doneH + 10) return MenuAction::Close;
  if (y < g.top) {
    for (int p = 0; p < 2; p++)
      if (x >= g.tabX[p] - 4 && x < g.tabX[p] + g.tabW[p] + 4) { sel_ = p ? PAGE1 : 0; return MenuAction::None; }
    return MenuAction::None;
  }
  int row = (y - g.top) / g.rowH;
  int item = (page() ? PAGE1 : 0) + row;
  int last = page() ? NITEMS : PAGE1;
  if (row < 0 || item >= last) return MenuAction::None;
  sel_ = item;
  if (x >= g.decX0 - 10 && x < g.valX0) return change(s, item, -1);
  if (x >= g.valX0) return change(s, item, +1);
  return MenuAction::None;
}

void Menu::draw(Canvas& c, const Settings& s, const Theme& th, uint32_t now) {
  const Palette& p = th.palette();
  Geo g = geo(c.width(), c.height());
  const float sc = g.s;
  const lgfx::IFont* sml = sc > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu12 : &fonts::DejaVu9;
  const lgfx::IFont* med = sc > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu18 : &fonts::DejaVu12;
  const lgfx::IFont* big = sc > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu24 : &fonts::DejaVu18;
  char buf[24];
  const int pg = page();

  c.fillScreen((uint32_t)p.bg);
  // page tabs
  for (int t = 0; t < 2; t++) {
    bool on = t == pg;
    if (on) c.fillSmoothRoundRect(g.tabX[t], g.tabY, g.tabW[t], g.tabH, (int)(6 * sc), mix(p.bg, p.lo, 0.6f));
    c.drawRoundRect(g.tabX[t], g.tabY, g.tabW[t], g.tabH, (int)(6 * sc), on ? (uint32_t)p.hi : mix(p.bg, p.mid, 0.6f));
    text(c, TABS[t], g.tabX[t] + g.tabW[t] / 2, g.tabY + g.tabH / 2, med, on ? p.hi : p.mid, textdatum_t::middle_center);
  }
  c.fillSmoothRoundRect(g.doneX, g.doneY, g.doneW, g.doneH, (int)(6 * sc), mix(p.bg, p.mid, 0.35f));
  c.drawRoundRect(g.doneX, g.doneY, g.doneW, g.doneH, (int)(6 * sc), (uint32_t)p.hi);
  text(c, "DONE", g.doneX + g.doneW / 2, g.doneY + g.doneH / 2, med, p.accent, textdatum_t::middle_center);
  line(c, 0, g.titleH, g.W, g.titleH, p.mid, 1.4f * sc);

  const int first = pg ? PAGE1 : 0, last = pg ? NITEMS : PAGE1;
  for (int it = first; it < last; it++) {
    int r = it - first;
    int y0 = g.top + r * g.rowH, yc = y0 + g.rowH / 2;
    if (it == sel_) c.fillRect(0, y0, g.W, g.rowH, mix(p.bg, p.lo, 0.45f));
    if (r) line(c, 8 * sc, y0, g.W - 8 * sc, y0, mix(p.bg, p.lo, 0.8f), 1.0f);
    text(c, LABELS[it], (int)(14 * sc), yc, med, it == sel_ ? p.hi : p.mid, textdatum_t::middle_left);

    int bh = g.rowH - (int)(8 * sc);
    for (int side = 0; side < 2; side++) {
      int x0 = side ? g.incX0 : g.decX0, x1 = side ? g.incX1 : g.decX1;
      c.drawRoundRect(x0, yc - bh / 2, x1 - x0, bh, (int)(5 * sc), (uint32_t)p.mid);
      if (it == GHOSTS) {   // word buttons for an action row
        text(c, side ? "LEARN" : "CLEAR", (x0 + x1) / 2, yc, sml, p.hi, textdatum_t::middle_center);
        continue;
      }
      float ax = (x0 + x1) / 2.0f, aw = 6 * sc, ah = 8 * sc;
      float dir = side ? 1 : -1;
      line(c, ax - dir * aw / 2, yc - ah, ax + dir * aw / 2, (float)yc, p.hi, 2.2f * sc);
      line(c, ax + dir * aw / 2, (float)yc, ax - dir * aw / 2, yc + ah, p.hi, 2.2f * sc);
    }

    int vx = (g.valX0 + g.valX1) / 2;
    if (it == VOLUME || it == BRIGHT || it == FILTER) {
      int v = it == VOLUME ? s.volume : it == BRIGHT ? s.bright : s.filter;
      int n = it == FILTER ? 3 : 10;
      int segW = (g.valX1 - g.valX0 - (int)(10 * sc)) / n;
      if (it == FILTER) segW = (g.valX1 - g.valX0 - (int)(80 * sc)) / n;
      for (int k = 0; k < n; k++) {
        int x = g.valX0 + (int)(5 * sc) + k * segW;
        int h = (int)(bh * (0.35f + 0.65f * (k + 1) / n));
        bool on = (k + 1) <= v && !(it == VOLUME && s.muted);
        c.fillSmoothRoundRect(x + 2, yc + bh / 2 - h, segW - 4, h, 2, on ? (uint32_t)p.hi : mix(p.bg, p.lo, 0.7f));
      }
      if (it == FILTER)
        text(c, FILTER_NAMES[s.filter & 3], g.valX1 - (int)(36 * sc), yc, med, p.hi, textdatum_t::middle_center);
    } else {
      const char* val = "";
      uint32_t vc = p.hi;
      switch (it) {
        case STYLE:   val = themeAt(s.theme)->name(); break;
        case COLOR:   val = themeAt(s.theme)->colorName(s.color); break;
        case SCAN:    val = s.scan ? "SWEEP" : "PULSE"; break;
        case SOUND:   val = s.muted ? "MUTED" : "ON"; break;
        case RANGE:   snprintf(buf, sizeof buf, "%.1f M", RANGE_M[s.range % RANGE_COUNT]); val = buf; break;
        case TARGETS: val = s.single ? "SINGLE" : "MULTI"; break;
        case GHOSTS:
          if (learnLeft >= 0) { snprintf(buf, sizeof buf, "LEARN %d", learnLeft); val = buf; vc = p.accent; }
          else if (s.ghostN) { snprintf(buf, sizeof buf, "%d SPOT%s", s.ghostN, s.ghostN > 1 ? "S" : ""); val = buf; }
          else val = "NONE";
          break;
        case MIRROR:  val = s.mirror ? "ON" : "OFF"; break;
      }
      if (it == COLOR) c.fillSmoothCircle(g.valX0 + (int)(18 * sc), yc, (int)(7 * sc), (uint32_t)p.hi);
      text(c, val, vx, yc, big, vc, textdatum_t::middle_center);
    }
  }

  if (pg == 1) {   // spare sixth row: a hint for the selected radar setting
    int yc = g.top + 5 * g.rowH + g.rowH / 2;
    const char* hint = "";
    switch (sel_) {
      case FILTER:  hint = "Hides targets that never move. Higher = stricter."; break;
      case TARGETS: hint = "SINGLE tracks one person and ignores most ghosts."; break;
      case GHOSTS:  hint = learnLeft >= 0 ? "Hold still, keep the area in front empty..."
                                          : "LEARN: aim at an empty area, stay behind it 5 s."; break;
      case RANGE:   hint = "Radar limit is 6 m ahead and 3 m to each side."; break;
      default:      hint = "Moving targets are always shown."; break;
    }
    text(c, hint, g.W / 2, yc, sml, p.mid, textdatum_t::middle_center);
  }
  (void)now;
}
