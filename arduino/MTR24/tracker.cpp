#include "tracker.h"
#include <math.h>
#include <stdlib.h>

static const float MATCH_MAX_MM = 900.0f;  // further than this = a different person
static const float SMOOTH = 0.45f;         // 0 = frozen, 1 = raw

void Tracker::setFilter(int level) {
  if (level < 0) level = 0;
  if (level >= FILTER_COUNT) level = FILTER_COUNT - 1;
  filter_ = FILTER_LEVELS[level];
}

void Tracker::setGhostSpots(const int16_t* xs, const int16_t* ys, int n) {
  spots_ = n < 0 ? 0 : (n > MAX_GHOST_SPOTS ? MAX_GHOST_SPOTS : n);
  for (int i = 0; i < spots_; i++) { spotX_[i] = xs[i]; spotY_[i] = ys[i]; }
}

bool Tracker::visible(const Track& t, uint32_t now) const {
  if (!t.alive) return false;
  if (t.hits < filter_.confirmFrames) return false;
  if (!t.everMoved) {
    if (filter_.hideStillMs && (uint32_t)(now - t.born_ms) > filter_.hideStillMs) return false;
    for (int i = 0; i < spots_; i++)
      if (hypotf(t.x_mm - spotX_[i], t.y_mm - spotY_[i]) < GHOST_SPOT_RADIUS_MM) return false;
  }
  return true;
}

int Tracker::update(const RadarFrame& f, uint32_t now) {
  bool used[N] = {false, false, false};
  int newMovers = 0;
  rawN = 0;

  for (int i = 0; i < 3; i++) {
    const RadarTarget& d = f.t[i];
    if (!d.valid) continue;
    float dx = mirror_ ? -d.x_mm : d.x_mm;
    float dy = d.y_mm;
    rawX[rawN] = dx; rawY[rawN] = dy; rawN++;

    // Nearest unused live track.
    int best = -1; float bestD = MATCH_MAX_MM;
    for (int k = 0; k < N; k++) {
      if (!tracks[k].alive || used[k]) continue;
      float dd = hypotf(tracks[k].x_mm - dx, tracks[k].y_mm - dy);
      if (dd < bestD) { bestD = dd; best = k; }
    }
    if (best < 0) {  // start a new track in a free slot
      for (int k = 0; k < N; k++) if (!tracks[k].alive && !used[k]) { best = k; break; }
      if (best < 0) continue;
      Track& t = tracks[best];
      t = Track();
      t.alive = true; t.x_mm = t.x0 = dx; t.y_mm = t.y0 = dy; t.born_ms = now;
      for (auto& g : gone_)
        if (g.used && (uint32_t)(now - g.died) < 10000 && hypotf(g.x - dx, g.y - dy) < GHOST_SPOT_RADIUS_MM) {
          t.born_ms = g.born; t.hits = 1000; g.used = false; break;   // same flickering spot: carry its age over
        }
    } else {
      Track& t = tracks[best];
      t.x_mm += (dx - t.x_mm) * SMOOTH;
      t.y_mm += (dy - t.y_mm) * SMOOTH;
    }
    Track& t = tracks[best];
    used[best] = true;
    if (t.hits < 60000) t.hits++;
    t.speed_cms = d.speed_cms;
    t.last_seen_ms = now;
    t.moving = abs(d.speed_cms) >= moving_cms_;
    if (t.moving || hypotf(t.x_mm - t.x0, t.y_mm - t.y0) > MOVED_DISTANCE_MM) t.everMoved = true;
  }
  expire(now);
  for (auto& t : tracks) {
    if (t.active && t.moving && !t.announced_moving) { t.announced_moving = true; newMovers++; }
    if (!t.moving) t.announced_moving = false;
  }
  return newMovers;
}

void Tracker::expire(uint32_t now) {
  for (auto& t : tracks) {
    if (t.alive && (uint32_t)(now - t.last_seen_ms) > (uint32_t)hold_ms_) {
      t.alive = false;
      if (!t.everMoved) {   // remember where a still target vanished (oldest slot reused)
        int k = 0;
        for (int i = 0; i < 4; i++) {
          if (!gone_[i].used) { k = i; break; }
          if (gone_[i].died < gone_[k].died) k = i;
        }
        gone_[k] = {t.x_mm, t.y_mm, t.born_ms, now, true};
      }
    }
    t.active = visible(t, now);
  }
}

int Tracker::count() const { int c = 0; for (auto& t : tracks) c += t.active; return c; }
int Tracker::movingCount() const { int c = 0; for (auto& t : tracks) c += (t.active && t.moving); return c; }
int Tracker::hiddenCount() const { int c = 0; for (auto& t : tracks) c += (t.alive && !t.active); return c; }

float Tracker::nearestMm() const {
  float best = -1;
  for (auto& t : tracks) {
    if (!t.active) continue;
    float r = hypotf(t.x_mm, t.y_mm);
    if (best < 0 || r < best) best = r;
  }
  return best;
}

// ------------------------------------------------------------------ ghost spot learning
void GhostLearner::add(float x, float y) {
  for (int i = 0; i < n_; i++) {
    float cx = sx_[i] / cnt_[i], cy = sy_[i] / cnt_[i];
    if (hypotf(x - cx, y - cy) < GHOST_SPOT_RADIUS_MM) { sx_[i] += x; sy_[i] += y; cnt_[i]++; return; }
  }
  if (n_ < 8) { sx_[n_] = x; sy_[n_] = y; cnt_[n_] = 1; n_++; }
}

int GhostLearner::result(int16_t* xs, int16_t* ys) const {
  // keep the clusters seen most often (a real ghost shows up in most frames)
  int order[8]; for (int i = 0; i < n_; i++) order[i] = i;
  for (int i = 0; i < n_; i++) for (int j = i + 1; j < n_; j++) if (cnt_[order[j]] > cnt_[order[i]]) { int t = order[i]; order[i] = order[j]; order[j] = t; }
  int out = 0;
  for (int k = 0; k < n_ && out < MAX_GHOST_SPOTS; k++) {
    int i = order[k];
    if (cnt_[i] < 12) continue;                      // in under ~1/4 of the frames: noise, not a ghost
    xs[out] = (int16_t)(sx_[i] / cnt_[i]); ys[out] = (int16_t)(sy_[i] / cnt_[i]); out++;
  }
  return out;
}
