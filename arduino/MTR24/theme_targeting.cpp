// TARGETING style: forward-looking vector HUD. Targets are projected onto a perspective floor
// grid; the nearest one gets lock-on brackets that close in and lock after holding steady.
// Original design.
#include "theme.h"
#include <stdio.h>
#include <string.h>

using namespace gfx;

namespace {
const Palette PAL[] = {
  {0x0A0702, 0x3D2A08, 0xC98A12, 0xFFC233, 0xFFF1C9, 0xFF4A2E},   // AMBER
  {0x020A0C, 0x0E3A44, 0x1FA5BF, 0x6FF2FF, 0xE2FDFF, 0xFF6A3D},   // CYAN
  {0x0B0303, 0x40100E, 0xC4261D, 0xFF5B47, 0xFFD9D2, 0xFFC233},   // RED
};
const char* NAMES[] = {"AMBER", "CYAN", "RED"};
const float D_MIN = 450.0f;   // closest depth drawn (mm)
}

class TargetingTheme : public Theme {
  int col_ = 0;
  int lockIdx_ = -1;
  float lockP_ = 0;           // 0..1 lock progress
  bool locked_ = false;

  // projection
  // Perspective with the virtual camera pulled back by D0 so far targets don't crowd the horizon.
  static constexpr float D0 = 2800.0f;
  float cx_, yh_, K_, F_, yBot_, yFar_;
  void proj(float x_mm, float d_mm, float& sx, float& sy) const {
    d_mm = fmaxf(d_mm, D_MIN);
    sx = cx_ + x_mm * F_ / (d_mm + D0);
    sy = yh_ + K_ / (d_mm + D0);
  }

public:
  const char* name() const override { return "TARGETING"; }
  int colorCount() const override { return 3; }
  const char* colorName(int i) const override { return NAMES[i % 3]; }
  void setColor(int i) override { col_ = i % 3; }
  const Palette& palette() const override { return PAL[col_]; }
  SoundStyle soundStyle() const override { return SoundStyle::Targeting; }

  void draw(Canvas& c, const FrameCtx& f) override {
    const Palette& p = PAL[col_];
    const float s = S(c);
    const int W = c.width(), H = c.height();
    const lgfx::IFont* big = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu24 : &fonts::DejaVu18;
    const lgfx::IFont* med = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu18 : &fonts::DejaVu12;
    const lgfx::IFont* sml = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu12 : &fonts::DejaVu9;
    const lgfx::IFont* tiny = &fonts::DejaVu9;
    char buf[40];

    const float R = f.range_mm;
    cx_ = W / 2.0f;
    yFar_ = 104 * s;            // where the far range line sits
    yBot_ = H - 24 * s;         // where D_MIN sits
    float ratio = (R + D0) / (D_MIN + D0);
    yh_ = (ratio * yFar_ - yBot_) / (ratio - 1.0f);     // vanishing line (above the grid)
    K_ = (yBot_ - yh_) * (D_MIN + D0);
    F_ = (W / 2.0f - 6 * s) * (R + D0) / (R * tanf(deg2rad(SECTOR_HALF_DEG)));

    c.fillScreen((uint32_t)p.bg);

    // --- perspective floor grid
    const float depths[] = {500, 1000, 1500, 2000, 3000, 4000, 5000, 6000};
    for (float d : depths) {
      if (d > R + 1) break;
      float x0, y, x1, y1;
      proj(-1e5f, d, x0, y); proj(1e5f, d, x1, y1);
      bool major = fmodf(d, 1000) < 1;
      line(c, 0, y, W, y, major ? p.lo : mix(p.bg, p.lo, 0.6f), 1.0f);
      if (major || d < 600) {
        snprintf(buf, sizeof buf, "%.1f", d / 1000.0f);
        text(c, buf, W - (int)(4 * s), (int)y - 1, tiny, p.mid, textdatum_t::bottom_right);
      }
    }
    for (float x = -4000; x <= 4000; x += 500) {
      float xa, ya, xb, yb;
      proj(x, R, xa, ya); proj(x, D_MIN, xb, yb);
      line(c, xa, ya, xb, yb, fabsf(x) < 1 ? mix(p.lo, p.mid, 0.5f) : p.lo, 1.0f);
    }
    // horizon + centre reticle
    line(c, 0, yFar_, W, yFar_, p.mid, 1.4f * s);
    float ry = yFar_ - 16 * s;
    line(c, cx_ - 16 * s, ry, cx_ - 5 * s, ry, p.mid, 1.4f * s);
    line(c, cx_ + 5 * s, ry, cx_ + 16 * s, ry, p.mid, 1.4f * s);
    line(c, cx_, ry - 12 * s, cx_, ry - 4 * s, p.mid, 1.4f * s);

    // --- scan beam
    const ScanEngine& sc = *f.scan;
    if (sc.mode() == ScanMode::Pulse) {
      float d = fmaxf(sc.pulseFrac() * R, D_MIN);
      for (int k = 3; k >= 0; k--) {
        float dd = fmaxf(d - k * 180.0f, D_MIN);
        float y = yh_ + K_ / (dd + D0);
        line(c, 0, y, W, y, k == 0 ? p.hi : mix(p.bg, p.mid, 0.45f / (k + 0.5f)), k == 0 ? 2.0f * s : 1.6f * s);
      }
    } else {
      for (int k = 8; k >= 0; k--) {
        float b = sc.sweepDeg() - sc.sweepDir() * k * 2.0f;
        if (fabsf(b) > SECTOR_HALF_DEG) continue;
        float xf, yf, xn, yn;
        proj(tanf(deg2rad(b)) * R, R, xf, yf);
        proj(tanf(deg2rad(b)) * D_MIN, D_MIN, xn, yn);
        line(c, xf, yf, xn, yn, k == 0 ? p.hi : mix(p.bg, p.mid, 0.5f * (1 - k / 9.0f)), k == 0 ? 2.0f * s : 1.6f * s);
      }
    }

    // --- choose lock target: nearest active track in range
    int best = -1; float bestR = 1e9;
    for (int i = 0; i < Tracker::N; i++) {
      const Track& t = f.tr->tracks[i];
      if (!t.active) continue;
      float r = hypotf(t.x_mm, t.y_mm);
      if (r <= R && r < bestR) { bestR = r; best = i; }
    }
    if (best != lockIdx_) { lockIdx_ = best; lockP_ = 0; locked_ = false; }
    if (best >= 0) {
      lockP_ = fminf(1.0f, lockP_ + f.dt / 1100.0f);
      if (lockP_ >= 1.0f && !locked_) { locked_ = true; sound(Fx::Lock); }
    }

    // --- targets
    for (int i = 0; i < Tracker::N; i++) {
      const Track& t = f.tr->tracks[i];
      if (!t.active) continue;
      float r = hypotf(t.x_mm, t.y_mm);
      if (r > R) continue;
      float sx, sy;
      proj(t.x_mm, t.y_mm, sx, sy);
      float sz = (6 + 10 * (1 - clamp01(r / R))) * s;
      uint32_t col = t.moving ? p.hi : p.mid;
      // diamond
      line(c, sx, sy - sz, sx + sz, sy, col, 1.8f * s);
      line(c, sx + sz, sy, sx, sy + sz, col, 1.8f * s);
      line(c, sx, sy + sz, sx - sz, sy, col, 1.8f * s);
      line(c, sx - sz, sy, sx, sy - sz, col, 1.8f * s);
      if (t.moving) c.fillSmoothCircle((int)sx, (int)sy, (int)(sz * 0.35f), (uint32_t)p.hi);
      // fresh scan hit: expanding flash ring
      const Blip& b = sc.blips[i];
      if (b.live) {
        float a = b.age(f.now);
        if (a < 0.5f) ring(c, sx, sy, sz * (1.2f + a * 2.5f), mix(p.bg, p.accent, 1.0f - a * 2), 1.4f * s);
      }
      snprintf(buf, sizeof buf, "%.1f%s", r / 1000.0f, t.moving ? " MV" : "");
      text(c, buf, (int)sx, (int)(sy + sz + 3 * s), tiny, col, textdatum_t::top_center);

      if (i == lockIdx_) {
        float gap = sz * (1.35f + 2.6f * (1.0f - lockP_));
        float rot = (1.0f - lockP_) * 45.0f;
        bool blink = locked_ && (f.now / 250) % 2;
        uint32_t bc = locked_ ? (blink ? p.warn : p.accent) : p.accent;
        for (int q = 0; q < 4; q++) {
          float ang = rot + 45 + q * 90;
          float ex, ey;
          polar(sx, sy, gap, ang, ex, ey);
          float a1x, a1y, a2x, a2y;
          polar(ex, ey, 8 * s, ang + 135, a1x, a1y);
          polar(ex, ey, 8 * s, ang - 135, a2x, a2y);
          line(c, ex, ey, a1x, a1y, bc, 2.0f * s);
          line(c, ex, ey, a2x, a2y, bc, 2.0f * s);
        }
      }
    }

    // --- heading tape (top)
    float tapeY = 22 * s;
    line(c, 40 * s, tapeY, W - 40 * s, tapeY, p.mid, 1.2f * s);
    for (int b = -60; b <= 60; b += 5) {
      float x = cx_ + b / 60.0f * (W / 2.0f - 40 * s);
      float len = (b % 30 == 0 ? 10 : (b % 15 == 0 ? 7 : 4)) * s;
      line(c, x, tapeY, x, tapeY + len, p.mid, 1.0f);
      if (b % 30 == 0) {
        snprintf(buf, sizeof buf, "%d", b);
        text(c, buf, (int)x, (int)(tapeY - 3 * s), tiny, p.mid, textdatum_t::bottom_center);
      }
    }
    if (lockIdx_ >= 0) {
      const Track& t = f.tr->tracks[lockIdx_];
      float b = atan2f(t.x_mm, t.y_mm) * 57.2957795f;
      float x = cx_ + fmaxf(-60, fminf(60, b)) / 60.0f * (W / 2.0f - 40 * s);
      c.fillTriangle((int)x, (int)(tapeY + 12 * s), (int)(x - 6 * s), (int)(tapeY + 22 * s), (int)(x + 6 * s),
                     (int)(tapeY + 22 * s), (uint32_t)p.hi);
    }

    // --- side readouts
    int m = (int)(8 * s);
    snprintf(buf, sizeof buf, "TGT %02d", f.tr->count());
    text(c, buf, m, (int)(44 * s), med, p.hi, textdatum_t::top_left);
    snprintf(buf, sizeof buf, "MOV %02d", f.tr->movingCount());
    text(c, buf, m, (int)(64 * s), med, p.hi, textdatum_t::top_left);
    if (lockIdx_ >= 0) {
      const Track& t = f.tr->tracks[lockIdx_];
      snprintf(buf, sizeof buf, "%.1f M", hypotf(t.x_mm, t.y_mm) / 1000.0f);
      text(c, buf, W - m, (int)(42 * s), big, p.hi, textdatum_t::top_right);
      snprintf(buf, sizeof buf, "BRG %+d", (int)lroundf(atan2f(t.x_mm, t.y_mm) * 57.2957795f));
      text(c, buf, W - m, (int)(68 * s), sml, p.mid, textdatum_t::top_right);
    } else {
      text(c, "--.- M", W - m, (int)(42 * s), big, p.mid, textdatum_t::top_right);
    }
    const char* status = lockIdx_ < 0 ? "SCANNING" : (locked_ ? "LOCKED" : "ACQUIRING");
    uint32_t stc = locked_ ? p.warn : p.hi;
    if (!(lockIdx_ >= 0 && !locked_ && (f.now / 200) % 2)) text(c, status, (int)cx_, (int)(52 * s), med, stc, textdatum_t::top_center);

    // corner brackets
    float L = 18 * s, e = 3 * s;
    line(c, W - e, H - e, W - e - L, H - e, p.mid, 1.4f * s); line(c, W - e, H - e, W - e, H - e - L, p.mid, 1.4f * s);

    // bottom status line
    snprintf(buf, sizeof buf, "%s  %.1f M%s%s", sc.mode() == ScanMode::Pulse ? "PULSE" : "SWEEP", R / 1000.0f,
             f.muted ? "  MUTE" : "", f.demo ? "  DEMO" : "");
    text(c, buf, (int)cx_, H - (int)(4 * s), tiny, p.mid, textdatum_t::bottom_center);
    if (f.battery >= 0) {
      snprintf(buf, sizeof buf, "PWR %d%%", f.battery);
      text(c, buf, W - (int)(26 * s), H - (int)(4 * s), tiny, f.battery < 15 ? p.warn : p.mid, textdatum_t::bottom_right);
    }

    if (!f.linked && (f.now / 500) % 2) {
      int bw = (int)(260 * s), bh = (int)(40 * s);
      c.fillRect((int)cx_ - bw / 2, H / 2 - bh / 2, bw, bh, (uint32_t)p.bg);
      c.drawRect((int)cx_ - bw / 2, H / 2 - bh / 2, bw, bh, (uint32_t)p.warn);
      text(c, "SENSOR LINK LOST", (int)cx_, H / 2, med, p.warn, textdatum_t::middle_center);
    }
  }
};

Theme* makeTargetingTheme() { static TargetingTheme t; return &t; }
