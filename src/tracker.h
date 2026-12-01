#pragma once
// Turns raw radar frames into stable on-screen tracks. Plain C++, testable on a PC.
//  - Matches each new detection to the nearest existing track, so markers don't jump
//    between people when the radar reshuffles its slots.
//  - Holds a lost track for TRACK_HOLD_MS so brief dropouts don't flicker.
//  - Light smoothing on position.
//  - GHOST FILTER (settings):
//      * a detection must persist for a few frames before it is shown (confirm),
//      * a target that has never moved since it appeared is hidden after a while
//        (radar ghosts sit perfectly still; real people almost always move at some point),
//      * learned ghost spots: still targets inside a learned spot are hidden immediately.
//        Anything that moves is always shown, even inside a ghost spot.
//  "active" = visible on screen. Everything downstream (screens, sounds, counts) uses it.

#include <stdint.h>
#include "ld2450.h"

struct Track {
  bool     alive = false;            // being tracked (may still be hidden by the filter)
  bool     active = false;           // alive AND passes the ghost filter -> drawn
  float    x_mm = 0, y_mm = 0;       // smoothed position (already mirrored if configured)
  float    x0 = 0, y0 = 0;           // where it first appeared
  int16_t  speed_cms = 0;
  uint32_t last_seen_ms = 0;
  uint32_t born_ms = 0;
  uint16_t hits = 0;                 // frames seen
  bool     moving = false;
  bool     everMoved = false;
  bool     announced_moving = false; // for "new mover" sound hook
};

struct FilterLevel { uint16_t confirmFrames; uint32_t hideStillMs; };   // hideStillMs 0 = never hide
static const FilterLevel FILTER_LEVELS[] = {
  {1, 0},        // OFF
  {3, 20000},    // LOW:  0.3 s to confirm, hide never-moved targets after 20 s
  {5, 8000},     // MED:  0.5 s, 8 s
  {8, 3000},     // HIGH: 0.8 s, 3 s
};
static const int   FILTER_COUNT = 4;
static const int   MAX_GHOST_SPOTS = 4;
static const float GHOST_SPOT_RADIUS_MM = 450.0f;
static const float MOVED_DISTANCE_MM = 500.0f;   // drifting this far from where it appeared counts as moving

class Tracker {
public:
  static const int N = 3;
  Track tracks[N];

  // Raw detections from the most recent frame (mirrored), for learning ghost spots.
  float rawX[3] = {0, 0, 0}, rawY[3] = {0, 0, 0};
  int   rawN = 0;

  Tracker(int hold_ms, int moving_cms, bool mirror)
    : hold_ms_(hold_ms), moving_cms_(moving_cms), mirror_(mirror) {}

  // Returns the number of VISIBLE tracks that just started moving (for a sound cue).
  int update(const RadarFrame& f, uint32_t now_ms);
  void expire(uint32_t now_ms);

  int   count() const;
  int   movingCount() const;
  float nearestMm() const;   // -1 if none
  int   hiddenCount() const; // alive but filtered out (shown as a small counter on screen)

  void  setMirror(bool m) { mirror_ = m; }
  void  setFilter(int level);
  void  setGhostSpots(const int16_t* xs, const int16_t* ys, int n);

private:
  int  hold_ms_;
  int  moving_cms_;
  bool mirror_;
  FilterLevel filter_ = FILTER_LEVELS[1];
  float spotX_[MAX_GHOST_SPOTS], spotY_[MAX_GHOST_SPOTS];
  int   spots_ = 0;
  // Still targets that recently dropped out. Ghosts flicker; a still target reappearing in the
  // same place inherits the original's age so the "never moved" timer keeps running.
  struct Gone { float x, y; uint32_t born, died; bool used; };
  Gone gone_[4] = {};
  bool  visible(const Track& t, uint32_t now) const;
};

// Clusters raw detections collected while learning into at most MAX_GHOST_SPOTS spots.
class GhostLearner {
public:
  void reset() { n_ = 0; }
  void add(float x, float y);
  int  result(int16_t* xs, int16_t* ys) const;   // returns count, writes centres
private:
  float sx_[8], sy_[8]; int cnt_[8]; int n_ = 0;
};
