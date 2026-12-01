#pragma once
// Scan engine shared by all styles: runs the pulse (expanding ring) or sweep (side-to-side
// beam), and "paints" a blip whenever the wavefront crosses a tracked target. Styles draw
// the blips however they like; the engine also fires the ping / return sound hooks.
#include <stdint.h>
#include "tracker.h"
#include "settings.h"

#ifndef BLIP_FADE_MS
#define BLIP_FADE_MS 1400
#endif
#ifndef SECTOR_HALF_DEG
#define SECTOR_HALF_DEG 60
#endif
#ifndef SWEEP_PERIOD_MS
#define SWEEP_PERIOD_MS 1500
#endif

struct Blip {
  float    x_mm = 0, y_mm = 0, range_mm = 0, bearing = 0;
  uint32_t t = 0;
  bool     moving = false, live = false;
  float    age(uint32_t now) const { return (now - t) / (float)BLIP_FADE_MS; }   // 0 fresh .. 1 gone
};

struct ScanHooks {
  void (*onPulse)(float nearest_m) = nullptr;              // once per pulse / sweep pass
  void (*onBlip)(float range_m, bool moving) = nullptr;
};

class ScanEngine {
public:
  Blip      blips[Tracker::N];
  ScanHooks hooks;

  void update(const Tracker& tr, uint32_t now, ScanMode mode, float range_mm);

  ScanMode mode() const { return mode_; }
  float    pulseFrac() const { return pulsePhase_; }      // 0..1 wavefront position (pulse mode)
  float    sweepDeg() const { return sweepDeg_; }         // beam bearing (sweep mode)
  int      sweepDir() const { return sweepDir_; }         // +1 moving right, -1 moving left
  float    rangeMm() const { return range_; }

private:
  ScanMode mode_ = ScanMode::Pulse;
  float    pulsePhase_ = 0, prevR_ = 0;
  float    sweepDeg_ = -SECTOR_HALF_DEG, prevSweep_ = -SECTOR_HALF_DEG;
  int      sweepDir_ = 1;
  uint32_t last_ = 0;
  float    range_ = 6000;
  void paint(int i, const Track& t, uint32_t now);
};
