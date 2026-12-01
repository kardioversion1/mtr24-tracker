#pragma once
// Drawing helpers shared by every style. No Arduino / board headers here, so the themes
// can also be compiled on a PC to render preview screenshots (tools/preview_themes.cpp).
#ifndef LGFX_USE_V1
#define LGFX_USE_V1
#endif
#include <LovyanGFX.hpp>
#include <math.h>
#include <stdint.h>

using Canvas = LGFX_Sprite;

struct Palette {
  uint32_t bg, lo, mid, hi, accent, warn;   // 0xRRGGBB
};

namespace gfx {

inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float deg2rad(float d) { return d * 0.01745329252f; }

inline uint32_t mix(uint32_t a, uint32_t b, float k) {
  k = clamp01(k);
  auto ch = [&](int s) {
    int ca = (a >> s) & 0xFF, cb = (b >> s) & 0xFF;
    return (uint32_t)(ca + (cb - ca) * k + 0.5f) << s;
  };
  return ch(16) | ch(8) | ch(0);
}
inline uint32_t dim(uint32_t c, float k) { return mix(0, c, k); }

// Bearing convention used everywhere: 0 deg = straight ahead (screen up), + = right.
inline void polar(float cx, float cy, float r, float bearingDeg, float& x, float& y) {
  float a = deg2rad(bearingDeg);
  x = cx + r * sinf(a);
  y = cy - r * cosf(a);
}

// Anti-aliased arc made of short smooth segments. width <= 1.2 -> hairline.
inline void arc(Canvas& c, float cx, float cy, float r, float b0, float b1, uint32_t col, float width = 1.0f) {
  if (r < 1) return;
  int n = (int)fmaxf(6, fabsf(b1 - b0) / 2.5f);
  float px, py;
  polar(cx, cy, r, b0, px, py);
  for (int i = 1; i <= n; i++) {
    float x, y;
    polar(cx, cy, r, b0 + (b1 - b0) * i / n, x, y);
    if (width <= 1.2f) c.drawSmoothLine((int)px, (int)py, (int)x, (int)y, (uint32_t)col);
    else c.drawWideLine(px, py, x, y, width * 0.5f, (uint32_t)col);
    px = x; py = y;
  }
}

inline void line(Canvas& c, float x0, float y0, float x1, float y1, uint32_t col, float width = 1.0f) {
  if (width <= 1.2f) c.drawSmoothLine((int)x0, (int)y0, (int)x1, (int)y1, (uint32_t)col);
  else c.drawWideLine(x0, y0, x1, y1, width * 0.5f, (uint32_t)col);
}

// Soft glowing dot: a few concentric AA circles fading outwards.
inline void glowDot(Canvas& c, float x, float y, float r, uint32_t col, uint32_t bg, float intensity) {
  intensity = clamp01(intensity);
  c.fillSmoothCircle((int)x, (int)y, (int)(r * 2.2f), mix(bg, col, 0.12f * intensity));
  c.fillSmoothCircle((int)x, (int)y, (int)(r * 1.5f), mix(bg, col, 0.30f * intensity));
  c.fillSmoothCircle((int)x, (int)y, (int)r, mix(bg, col, intensity));
  c.fillSmoothCircle((int)x, (int)y, (int)fmaxf(1, r * 0.45f), mix(bg, 0xFFFFFF, 0.55f * intensity));
}

inline void ring(Canvas& c, float x, float y, float r, uint32_t col, float width = 1.6f) {
  arc(c, x, y, r, 0, 360, col, width);
}

inline void text(Canvas& c, const char* s, int x, int y, const lgfx::IFont* f, uint32_t col, textdatum_t d) {
  c.setFont(f);
  c.setTextColor((uint32_t)col);
  c.setTextDatum(d);
  c.drawString(s, x, y);
}

// Subtle CRT scanlines (every 3rd row darkened toward black).
inline void scanlines(Canvas& c, uint32_t bg) {
  uint32_t s = dim(bg, 0.35f);
  for (int y = 1; y < c.height(); y += 3) c.drawFastHLine(0, y, c.width(), s);
}

// Settings gear (bottom-left corner on every style).
inline void gear(Canvas& c, float x, float y, float r, uint32_t col, uint32_t bg) {
  for (int k = 0; k < 8; k++) {                       // teeth
    float a = k * 45.0f, x0, y0, x1, y1;
    polar(x, y, r * 0.62f, a, x0, y0);
    polar(x, y, r * 1.0f, a, x1, y1);
    c.drawWideLine(x0, y0, x1, y1, r * 0.17f, (uint32_t)col);
  }
  c.fillSmoothCircle((int)x, (int)y, (int)(r * 0.72f), (uint32_t)col);
  c.fillSmoothCircle((int)x, (int)y, (int)fmaxf(2, r * 0.30f), (uint32_t)bg);
}
inline void gearPos(const Canvas& c, float& x, float& y, float& r) {
  float s = c.width() / 480.0f;
  r = 11 * s; x = 20 * s; y = c.height() - 20 * s;
}
// Generous finger-sized hit box around the gear.
inline bool gearHit(const Canvas& c, int tx, int ty) {
  float s = c.width() / 480.0f;
  return tx < 64 * s && ty > c.height() - 64 * s;
}

}  // namespace gfx
