#include "scan.h"
#include "synth.h"   // pulseIntervalMs()
#include <math.h>

void ScanEngine::paint(int i, const Track& t, uint32_t now) {
  Blip& b = blips[i];
  b.x_mm = t.x_mm; b.y_mm = t.y_mm;
  b.range_mm = hypotf(t.x_mm, t.y_mm);
  b.bearing = atan2f(t.x_mm, t.y_mm) * 57.2957795f;
  b.t = now; b.moving = t.moving; b.live = true;
  if (hooks.onBlip) hooks.onBlip(b.range_mm / 1000.0f, t.moving);
}

void ScanEngine::update(const Tracker& tr, uint32_t now, ScanMode mode, float range_mm) {
  uint32_t dt = last_ ? now - last_ : 0;
  if (dt > 200) dt = 200;                  // e.g. returning from the menu: don't jump
  last_ = now;
  range_ = range_mm;
  if (mode != mode_) { mode_ = mode; prevR_ = 0; pulsePhase_ = 0; }

  float near_mm = tr.nearestMm();
  float nearM = near_mm / 1000.0f;

  if (mode_ == ScanMode::Pulse) {
    pulsePhase_ += dt / (float)pulseIntervalMs(nearM);
    if (pulsePhase_ >= 1.0f) {
      pulsePhase_ = fmodf(pulsePhase_, 1.0f);
      prevR_ = 0;
      if (hooks.onPulse) hooks.onPulse(near_mm > 0 && near_mm <= range_ ? nearM : -1.0f);
    }
    float r = pulsePhase_ * range_;
    for (int i = 0; i < Tracker::N; i++) {
      const Track& t = tr.tracks[i];
      if (!t.active) continue;
      float tr_mm = hypotf(t.x_mm, t.y_mm);
      if (tr_mm > prevR_ && tr_mm <= r) paint(i, t, now);
    }
    prevR_ = r;
  } else {
    float span = 2.0f * SECTOR_HALF_DEG;
    float step = span * dt / (float)SWEEP_PERIOD_MS;
    float s = sweepDeg_ + sweepDir_ * step;
    if (s > SECTOR_HALF_DEG)  { s = 2 * SECTOR_HALF_DEG - s;  sweepDir_ = -1; prevSweep_ = SECTOR_HALF_DEG;
                                if (hooks.onPulse) hooks.onPulse(near_mm > 0 && near_mm <= range_ ? nearM : -1.0f); }
    if (s < -SECTOR_HALF_DEG) { s = -2 * SECTOR_HALF_DEG - s; sweepDir_ = 1;  prevSweep_ = -SECTOR_HALF_DEG;
                                if (hooks.onPulse) hooks.onPulse(near_mm > 0 && near_mm <= range_ ? nearM : -1.0f); }
    sweepDeg_ = s;
    float lo = fminf(prevSweep_, s), hi = fmaxf(prevSweep_, s);
    for (int i = 0; i < Tracker::N; i++) {
      const Track& t = tr.tracks[i];
      if (!t.active) continue;
      if (hypotf(t.x_mm, t.y_mm) > range_) continue;
      float b = atan2f(t.x_mm, t.y_mm) * 57.2957795f;
      if (b >= lo && b <= hi) paint(i, t, now);
    }
    prevSweep_ = s;
  }
  for (auto& b : blips) if (b.live && b.age(now) >= 1.0f) b.live = false;
}
