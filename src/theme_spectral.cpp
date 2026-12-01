// SPECTRAL style: paranormal-investigator field meter. A segmented field-strength bar, an
// oscilloscope trace that gets agitated as something approaches or moves, a mini radar,
// and detector clicks whose rate climbs with field strength. Original design.
#include "theme.h"
#include <stdio.h>
#include <string.h>

using namespace gfx;

namespace {
const Palette PAL[] = {
  {0x060904, 0x24380F, 0x6BB524, 0xC6FF4A, 0xF2FFD6, 0xFF4B2B},   // TOXIC
  {0x07040B, 0x2D1A45, 0x7B45C2, 0xC79BFF, 0xF1E6FF, 0xFF4B7A},   // VIOLET
  {0x02070B, 0x123548, 0x2C8FB8, 0x7FE3FF, 0xE0FAFF, 0xFF5A3C},   // ICE
};
const char* NAMES[] = {"TOXIC", "VIOLET", "ICE"};
}

class SpectralTheme : public Theme {
  int col_ = 0;
  float level_ = 0, peak_ = 0, motion_ = 0;
  float tickAcc_ = 0, phase_ = 0;
  uint32_t rng_ = 0xC0FFEE;
  float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return (rng_ >> 8) / 16777216.0f; }

public:
  const char* name() const override { return "SPECTRAL"; }
  int colorCount() const override { return 3; }
  const char* colorName(int i) const override { return NAMES[i % 3]; }
  void setColor(int i) override { col_ = i % 3; }
  const Palette& palette() const override { return PAL[col_]; }
  SoundStyle soundStyle() const override { return SoundStyle::Spectral; }

  void draw(Canvas& c, const FrameCtx& f) override {
    const Palette& p = PAL[col_];
    const float s = S(c);
    const int W = c.width(), H = c.height();
    const lgfx::IFont* big = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu40 : &fonts::DejaVu24;
    const lgfx::IFont* med = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu18 : &fonts::DejaVu12;
    const lgfx::IFont* sml = s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu12 : &fonts::DejaVu9;
    char buf[40];
    const float R = f.range_mm;
    const float dt = f.dt / 1000.0f;

    // --- field level from nearest target + motion
    float near = f.tr->nearestMm();
    float target = 0;
    if (near > 0 && near <= R) target = powf(1.0f - clamp01((near - 500) / fmaxf(R - 500, 1)), 0.8f);
    float mv = f.tr->movingCount() > 0 ? 1.0f : 0.0f;
    motion_ += (mv - motion_) * fminf(1, dt * 3);
    target = clamp01(target + 0.12f * motion_ * (target > 0));
    level_ += (target - level_) * fminf(1, dt * (target > level_ ? 7.0f : 1.6f));
    if (level_ > peak_) peak_ = level_; else peak_ = fmaxf(level_, peak_ - dt * 0.25f);

    // --- detector clicks
    float rate = near > 0 && near <= R ? 1.0f + level_ * level_ * 26.0f : 0.5f;
    tickAcc_ += dt * rate;
    while (tickAcc_ >= 1.0f) { tickAcc_ -= 0.6f + 0.8f * rnd(); sound(Fx::Tick); }

    c.fillScreen((uint32_t)p.bg);
    int m = (int)(10 * s);

    // --- title row
    text(c, "SPECTRAL FIELD METER", m, (int)(6 * s), med, p.hi, textdatum_t::top_left);
    snprintf(buf, sizeof buf, "ENT %02d", f.tr->count());
    text(c, buf, W - m, (int)(6 * s), med, p.hi, textdatum_t::top_right);

    // --- segmented meter
    const int NSEG = 24;
    float mx = 12 * s, my = 32 * s, mw = W - 24 * s, mh = 44 * s, gap = 3 * s;
    float sw = (mw - gap * (NSEG - 1)) / NSEG;
    int lit = (int)lroundf(level_ * NSEG);
    int pk = (int)lroundf(peak_ * NSEG) - 1;
    for (int i = 0; i < NSEG; i++) {
      float k = i / (float)(NSEG - 1);
      uint32_t on = k < 0.6f ? mix(p.mid, p.hi, k / 0.6f) : (k < 0.85f ? mix(p.hi, p.warn, (k - 0.6f) / 0.25f) : p.warn);
      int x = (int)(mx + i * (sw + gap));
      int h = (int)(mh * (0.45f + 0.55f * k));
      int y = (int)(my + mh - h);
      if (i < lit) c.fillSmoothRoundRect(x, y, (int)sw, h, (int)(2 * s), (uint32_t)on);
      else {
        c.fillSmoothRoundRect(x, y, (int)sw, h, (int)(2 * s), mix(p.bg, p.lo, 0.55f));
        if (i == pk) c.fillSmoothRoundRect(x, y, (int)sw, (int)(4 * s), 1, (uint32_t)on);
      }
    }
    for (int v = 0; v <= 10; v += 2) {
      snprintf(buf, sizeof buf, "%d", v);
      text(c, buf, (int)(mx + v / 10.0f * mw), (int)(my + mh + 3 * s), &fonts::DejaVu9, p.mid, textdatum_t::top_center);
    }

    // --- oscilloscope
    float oy = 104 * s, oh = 96 * s, ox = 12 * s, ow = W - 24 * s;
    c.drawRect((int)ox, (int)oy, (int)ow, (int)oh, (uint32_t)p.lo);
    for (int gx = 1; gx < 10; gx++)
      for (float yy = oy + 4; yy < oy + oh; yy += 6 * s) c.drawPixel((int)(ox + gx * ow / 10), (int)yy, (uint32_t)p.lo);
    for (int gy = 1; gy < 4; gy++)
      for (float xx = ox + 4; xx < ox + ow; xx += 6 * s) c.drawPixel((int)xx, (int)(oy + gy * oh / 4), (uint32_t)p.lo);
    phase_ += dt * (2.0f + 10.0f * level_ + 6.0f * motion_);
    float amp = (0.06f + 0.85f * level_) * oh * 0.45f;
    float jit = (0.02f + 0.25f * motion_ * level_) * oh * 0.45f;
    float px = 0, py = 0;
    int N = (int)(ow / (3 * s));
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i <= N; i++) {
        float u = i / (float)N;
        float x = ox + u * ow;
        float w = sinf(u * 18.0f + phase_) * 0.6f + sinf(u * 47.0f - phase_ * 1.7f) * 0.3f +
                  sinf(u * 7.0f + phase_ * 0.4f) * 0.4f;
        float y = oy + oh / 2 - w * amp - (pass ? (rnd() - 0.5f) * 2 * jit : 0);
        if (i > 0) {
          if (pass == 0) line(c, px, py, x, y, mix(p.bg, p.mid, 0.35f), 5.0f * s);
          else line(c, px, py, x, y, p.hi, 1.6f * s);
        }
        px = x; py = y;
      }
    }

    // --- mini radar (bottom left)
    float rcx = 104 * s, rcy = H - 8 * s, rr = 96 * s;
    const float A = SECTOR_HALF_DEG;
    for (int k = 1; k <= 3; k++) arc(c, rcx, rcy, rr * k / 3, -A, A, k == 3 ? p.mid : p.lo, 1.0f);
    for (int b = -60; b <= 60; b += 30) { float x, y; polar(rcx, rcy, rr, b, x, y); line(c, rcx, rcy, x, y, p.lo, 1.0f); }
    const ScanEngine& sc = *f.scan;
    if (sc.mode() == ScanMode::Pulse) {
      float r = sc.pulseFrac() * rr;
      if (r > 2) arc(c, rcx, rcy, r, -A, A, p.hi, 1.8f * s);
    } else {
      float x, y; polar(rcx, rcy, rr, sc.sweepDeg(), x, y); line(c, rcx, rcy, x, y, p.hi, 1.8f * s);
    }
    for (const Blip& b : sc.blips) {
      if (!b.live) continue;
      float life = 1 - b.age(f.now);
      glowDot(c, rcx + b.x_mm * rr / R, rcy - b.y_mm * rr / R, (b.moving ? 4.5f : 3.0f) * s, b.moving ? p.hi : p.mid, p.bg, life);
    }

    // --- readouts (bottom right)
    float rx = W - m;
    snprintf(buf, sizeof buf, "%.1f", level_ * 10.0f);
    text(c, "FLUX", (int)(rx - 150 * s), (int)(214 * s), sml, p.mid, textdatum_t::top_left);
    text(c, buf, (int)rx, (int)(208 * s), big, level_ > 0.85f ? p.warn : p.hi, textdatum_t::top_right);
    if (near > 0 && near <= R) snprintf(buf, sizeof buf, "DIST %.1f M", near / 1000.0f);
    else snprintf(buf, sizeof buf, "DIST --.- M");
    text(c, buf, (int)rx, (int)(256 * s), med, p.hi, textdatum_t::top_right);
    bool contact = level_ > 0.7f && motion_ > 0.5f;
    if (contact && (f.now / 300) % 2) text(c, "CONTACT", (int)rx, (int)(282 * s), med, p.warn, textdatum_t::top_right);
    else {
      snprintf(buf, sizeof buf, "MOTION %s", f.tr->movingCount() ? "YES" : "NO");
      text(c, buf, (int)rx, (int)(282 * s), sml, p.mid, textdatum_t::top_right);
    }
    buf[0] = 0;
    snprintf(buf, sizeof buf, "%s%s%s", sc.mode() == ScanMode::Pulse ? "PULSE" : "SWEEP", f.muted ? "  MUTE" : "", f.demo ? "  DEMO" : "");
    text(c, buf, (int)rx, H - (int)(4 * s), &fonts::DejaVu9, p.mid, textdatum_t::bottom_right);
    if (f.battery >= 0 && s > 0.8f) {
      snprintf(buf, sizeof buf, "PWR %d%%", f.battery);
      text(c, buf, (int)(rx - 150 * s), H - (int)(4 * s), &fonts::DejaVu9, f.battery < 15 ? p.warn : p.mid, textdatum_t::bottom_left);
    }

    if (!f.linked && (f.now / 500) % 2) {
      int bw = (int)(260 * s), bh = (int)(40 * s);
      c.fillRoundRect(W / 2 - bw / 2, (int)(oy + oh / 2 - bh / 2), bw, bh, 8, (uint32_t)p.bg);
      c.drawRoundRect(W / 2 - bw / 2, (int)(oy + oh / 2 - bh / 2), bw, bh, 8, (uint32_t)p.warn);
      text(c, "SENSOR OFFLINE", W / 2, (int)(oy + oh / 2), med, p.warn, textdatum_t::middle_center);
    }
    scanlines(c, p.bg);
  }
};

Theme* makeSpectralTheme() { static SpectralTheme t; return &t; }
