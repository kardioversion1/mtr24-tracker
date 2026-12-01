// TRACKER style: phosphor fan display with range rings, pulse wavefront or sweeping beam,
// glowing blips. The original MTR-24 look, redrawn with anti-aliased graphics.
#include "theme.h"
#include <stdio.h>
#include <string.h>

using namespace gfx;

namespace {
const Palette PAL[] = {
  {0x040A05, 0x173D17, 0x3FA836, 0x8CFF7A, 0xD8FFD0, 0xFFD24A},   // GREEN
  {0x0A0602, 0x46290B, 0xB8741C, 0xFFB547, 0xFFE6B8, 0xFF5A3C},   // AMBER
  {0x02070B, 0x123548, 0x2C8FB8, 0x7FE3FF, 0xE0FAFF, 0xFFB547},   // ICE
  {0x0A0203, 0x461014, 0xB0242C, 0xFF5560, 0xFFD0D3, 0xFFD24A},   // RED
};
const char* NAMES[] = {"GREEN", "AMBER", "ICE", "RED"};
}

class TrackerTheme : public Theme {
  int col_ = 0;
public:
  const char* name() const override { return "TRACKER"; }
  int colorCount() const override { return 4; }
  const char* colorName(int i) const override { return NAMES[i % 4]; }
  void setColor(int i) override { col_ = i % 4; }
  const Palette& palette() const override { return PAL[col_]; }
  SoundStyle soundStyle() const override { return SoundStyle::Tracker; }

  void draw(Canvas& c, const FrameCtx& f) override {
    const Palette& p = PAL[col_];
    const float s = S(c);
    const int W = c.width(), H = c.height();
    const float cx = W / 2.0f, cy = H - 8 * s;
    const float R = fminf((W / 2.0f - 6 * s) / sinf(deg2rad(SECTOR_HALF_DEG)), cy - 64 * s);
    const float pxmm = R / f.range_mm;
    const float A = SECTOR_HALF_DEG;
    char buf[32];

    c.fillScreen((uint32_t)p.bg);

    // --- range rings + labels
    float step = f.range_mm <= 3000 ? 500 : 1000;
    for (float r = step; r < f.range_mm - 1; r += step) arc(c, cx, cy, r * pxmm, -A, A, p.lo, 1.0f);
    arc(c, cx, cy, R, -A, A, p.mid, 1.6f * s);
    for (float r = step; r <= f.range_mm + 1; r += step) {
      float lx, ly;
      polar(cx, cy, r * pxmm - 9 * s, A - 4, lx, ly);
      if (fmodf(r, 1000) < 1) snprintf(buf, sizeof buf, "%d", (int)(r / 1000));
      else snprintf(buf, sizeof buf, "%.1f", r / 1000);
      text(c, buf, (int)lx, (int)ly, s > 0.8f ? &fonts::DejaVu12 : &fonts::DejaVu9, p.mid, textdatum_t::middle_center);
    }
    // --- spokes and ticks
    for (int b = -(int)A; b <= (int)A; b += 15) {
      float x, y;
      polar(cx, cy, R, b, x, y);
      line(c, cx, cy, x, y, b == 0 ? mix(p.lo, p.mid, 0.5f) : p.lo, 1.0f);
    }
    for (int b = -(int)A; b <= (int)A; b += 5) {
      float x0, y0, x1, y1, len = (b % 15 == 0 ? 9 : 5) * s;
      polar(cx, cy, R + 2 * s, b, x0, y0);
      polar(cx, cy, R + 2 * s + len, b, x1, y1);
      line(c, x0, y0, x1, y1, p.mid, 1.0f);
    }

    // --- scan
    const ScanEngine& sc = *f.scan;
    if (sc.mode() == ScanMode::Pulse) {
      float r = sc.pulseFrac() * R;
      for (int k = 4; k >= 1; k--) {
        float rr = r - k * 7 * s;
        if (rr > 4) arc(c, cx, cy, rr, -A, A, mix(p.bg, p.mid, 0.55f / k), 1.4f * s);
      }
      if (r > 4) arc(c, cx, cy, r, -A, A, mix(p.mid, p.hi, 0.6f), 2.6f * s);
    } else {
      float b = sc.sweepDeg();
      // fading wedge behind the beam (thin triangle slices, brightest next to the beam)
      const int SL = 22; const float STEP = 1.1f;
      for (int k = SL; k >= 1; k--) {
        float b0 = b - sc.sweepDir() * k * STEP, b1 = b - sc.sweepDir() * (k - 1) * STEP;
        if (fminf(b0, b1) < -A || fmaxf(b0, b1) > A) continue;
        float x0, y0, x1, y1;
        polar(cx, cy, R, b0, x0, y0);
        polar(cx, cy, R, b1, x1, y1);
        float k01 = 1.0f - k / (float)(SL + 1);
        c.fillTriangle((int)cx, (int)cy, (int)x0, (int)y0, (int)x1, (int)y1, mix(p.bg, p.mid, 0.45f * k01 * k01));
      }
      float x, y;
      polar(cx, cy, R, b, x, y);
      line(c, cx, cy, x, y, p.hi, 2.4f * s);
    }

    // --- blips
    for (const Blip& b : sc.blips) {
      if (!b.live) continue;
      float life = 1.0f - b.age(f.now);
      float bx = cx + b.x_mm * pxmm, by = cy - b.y_mm * pxmm;
      float rad = (3.5f + 5.5f * (1.0f - clamp01(b.range_mm / f.range_mm))) * s * (0.75f + 0.25f * life);
      if (b.moving) glowDot(c, bx, by, rad, p.hi, p.bg, life);
      else {
        ring(c, bx, by, rad + 1.5f * s, mix(p.bg, p.hi, life), 1.8f * s);
        c.fillSmoothCircle((int)bx, (int)by, (int)fmaxf(1, rad * 0.35f), mix(p.bg, p.mid, life));
      }
    }

    // --- HUD
    const lgfx::IFont* big = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu24 : &fonts::DejaVu18;
    const lgfx::IFont* med = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu18 : &fonts::DejaVu12;
    const lgfx::IFont* sml = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu12 : &fonts::DejaVu9;
    int m = (int)(8 * s);
    text(c, "MTR-24", m, m - 2, s > 0.8f ? (const lgfx::IFont*)&fonts::Orbitron_Light_24 : &fonts::DejaVu18, p.hi, textdatum_t::top_left);
    snprintf(buf, sizeof buf, "TGT %02d", f.tr->count());
    text(c, buf, m, (int)(34 * s), med, p.hi, textdatum_t::top_left);

    float near = f.tr->nearestMm();
    if (near < 0) snprintf(buf, sizeof buf, "RNG --.- M");
    else snprintf(buf, sizeof buf, "RNG %.1f M", near / 1000.0f);
    text(c, buf, W - m, m - 2, big, p.hi, textdatum_t::top_right);
    snprintf(buf, sizeof buf, "MOV %02d", f.tr->movingCount());
    text(c, buf, W - m, (int)(34 * s), med, p.hi, textdatum_t::top_right);

    if (s > 0.8f) snprintf(buf, sizeof buf, "SECTOR 120 DEG / %.1f M", f.range_mm / 1000.0f);
    else snprintf(buf, sizeof buf, "%.1f M", f.range_mm / 1000.0f);
    text(c, buf, (int)cx, m, sml, p.mid, textdatum_t::top_center);
    if (f.battery >= 0) {
      int bw = (int)(30 * s), bh = (int)(11 * s), bx = (int)cx - bw / 2, by = (int)(26 * s);
      c.drawRoundRect(bx, by, bw, bh, 2, (uint32_t)p.mid);
      c.fillRect(bx + bw, by + bh / 3, (int)(2 * s) + 1, bh / 3 + 1, (uint32_t)p.mid);
      bool low = f.battery < 15;
      if (!low || (f.now / 400) % 2)
        c.fillRect(bx + 2, by + 2, (bw - 4) * f.battery / 100, bh - 4, (uint32_t)(low ? p.warn : p.mid));
    }
    text(c, sc.mode() == ScanMode::Pulse ? "PULSE" : "SWEEP", (int)(40 * s), H - m + 2, sml, p.mid, textdatum_t::bottom_left);
    buf[0] = 0;
    if (f.muted) snprintf(buf, sizeof buf, "MUTE");
    if (f.demo) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%sDEMO", f.muted ? "  " : "");
    text(c, buf, W - m, H - m + 2, sml, p.mid, textdatum_t::bottom_right);

    if (!f.linked && (f.now / 500) % 2) {
      int bw = (int)(260 * s), bh = (int)(40 * s);
      c.fillRoundRect((int)cx - bw / 2, H / 2 - bh / 2, bw, bh, 6, (uint32_t)p.bg);
      c.drawRoundRect((int)cx - bw / 2, H / 2 - bh / 2, bw, bh, 6, (uint32_t)p.warn);
      text(c, "RADAR LINK LOST", (int)cx, H / 2, med, p.warn, textdatum_t::middle_center);
    }
    scanlines(c, p.bg);
  }
};

Theme* makeTrackerTheme() { static TrackerTheme t; return &t; }
