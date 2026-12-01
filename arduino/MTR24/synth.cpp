#include "synth.h"
#include <math.h>

static const float TWO_PI_F = 6.28318530718f;

static inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
// 0 at 6 m, 1 at 0.5 m
static inline float nearness(float m) { return 1.0f - clamp01((m - 0.5f) / 5.5f); }

void Synth::add(Wave w, float f0, float f1, float amp, float ms, float delayMs,
                float attackMs, float decayTo, float vibHz, float vibDepth) {
  for (auto& v : v_) {
    if (v.on) continue;
    v = Voice();
    v.on = true; v.wave = w; v.f0 = f0; v.f1 = f1; v.amp = amp;
    v.len = (uint32_t)(ms * sr_ / 1000.0f);
    v.delay = (uint32_t)(delayMs * sr_ / 1000.0f);
    v.attack = (uint32_t)(attackMs * sr_ / 1000.0f) + 1;
    v.decay = (decayTo > 0 && v.len > 0) ? logf(decayTo) / v.len : 0;
    v.vibHz = vibHz; v.vibDepth = vibDepth;
    return;
  }
  // All voices busy: drop the sound rather than glitch.
}

bool Synth::busy() const {
  for (auto& v : v_) if (v.on) return true;
  return false;
}

// ---------------------------------------------------------------- helpers
// Note by semitones from A4 (440 Hz). at = start time in ms.
void Synth::note(Wave w, float semis, float amp, float ms, float at, float decayTo, float vib) {
  float f = 440.0f * powf(2.0f, semis / 12.0f);
  add(w, f, f, amp, ms, at, 4, decayTo, vib > 0 ? 5.5f : 0, vib);
}

// Burst of short computer bleeps with random pitches and little glides.
void Synth::chatter(int n, float t, float amp) {
  for (int i = 0; i < n; i++) {
    float f0 = 900 + rnd() * 2600, f1 = f0 * (0.6f + rnd() * 0.9f);
    float len = 30 + rnd() * 55;
    add(rnd() < 0.5f ? Sine : Square, f0, f1, amp * (rnd() < 0.5f ? 0.7f : 1.0f), len, t, 2, 0.3f);
    t += len + rnd() * 25;
  }
}

// ================================================================= TRACKER: military motion tracker
// Hard-edged sonar ping with a metallic ring; returns are short rising chirps that climb in pitch
// as the target closes. Klaxon-style alerts.
void Synth::soundTracker(Fx fx, float a, float b) {
  switch (fx) {
    case Fx::Ping: {
      add(Noise, 0, 0, 0.35f, 5, 0, 0.3f, 0.1f);                  // hard transmit click
      if (a < 0) {                                                // searching: lower, drier
        add(Sine, 700, 690, 0.36f, 380, 2, 2, 0.005f);
        add(Sine, 704, 694, 0.18f, 380, 2, 2, 0.005f);
        add(Sine, 1932, 1905, 0.05f, 150, 2, 1, 0.01f);
        return;
      }
      float k = nearness(a);
      float f = 780.0f * powf(2.0f, k * 0.9f);
      add(Sine, f, f * 0.995f, 0.55f, 520, 2, 2, 0.004f);         // body
      add(Sine, f * 1.006f, f * 1.0f, 0.30f, 520, 2, 2, 0.004f);  // detuned twin = metallic beating
      add(Sine, f * 2.76f, f * 2.74f, 0.10f, 180, 2, 1, 0.01f);   // bell-like overtone
      add(Square, f * 2.0f, f * 2.0f, 0.05f, 25, 2, 1, 0.1f);     // bite on the attack
      add(Sine, f, f * 0.99f, 0.14f, 300, 210, 8, 0.01f);         // echo off the room
      break;
    }
    case Fx::Return: {
      bool moving = b > 0.5f;
      float k = 1.0f - clamp01(a / 6.0f);
      float f = 1500.0f + 1300.0f * k;
      add(Sine, f * 0.82f, f * (moving ? 1.12f : 1.0f), 0.30f + 0.12f * k, 70, 0, 2, 0.08f);   // rising chirp
      add(Square, f * 1.64f, f * 2.2f, 0.05f, 40, 0, 1, 0.1f);
      break;
    }
    case Fx::NewMover:                                            // two-tone klaxon, twice
      for (int i = 0; i < 2; i++) {
        add(Square, 620, 620, 0.30f, 150, i * 320.0f, 4, 0.6f);
        add(Square, 820, 820, 0.30f, 150, i * 320.0f + 160, 4, 0.6f);
      }
      break;
    case Fx::Boot:                                                // power hum, relay clicks, 3 beeps, first ping
      add(Square, 110, 220, 0.18f, 700, 0, 200, 0.5f);
      add(Sine, 220, 440, 0.20f, 700, 0, 200, 0.5f);
      for (int i = 0; i < 3; i++) add(Noise, 0, 0, 0.45f, 6, 150.0f + i * 170, 0.3f, 0.1f);
      for (int i = 0; i < 3; i++) add(Square, 1000, 1000, 0.32f, 90, 800.0f + i * 180, 2, 0.6f);
      add(Noise, 0, 0, 0.35f, 5, 1450, 0.3f, 0.1f);
      add(Sine, 1100, 1095, 0.55f, 700, 1452, 2, 0.004f);
      add(Sine, 1106, 1100, 0.30f, 700, 1452, 2, 0.004f);
      break;
    case Fx::LinkLost:                                            // harsh low buzzer
      add(Square, 160, 150, 0.45f, 200, 0, 3, 0.6f);
      add(Square, 163, 153, 0.35f, 200, 0, 3, 0.6f);
      add(Square, 160, 150, 0.45f, 200, 300, 3, 0.6f);
      add(Square, 163, 153, 0.35f, 200, 300, 3, 0.6f);
      break;
    case Fx::Click:
      add(Noise, 0, 0, 0.30f, 6, 0, 0.3f, 0.1f);
      add(Square, 2400, 2400, 0.10f, 12, 0, 1, 0.2f);
      break;
    default: soundTargeting(fx, a, b);
  }
}

// ================================================================= TARGETING: space-fighter computer
// Bright bleeps and bloops, chirpy computer chatter, laser-style zaps, power-up whines.
void Synth::soundTargeting(Fx fx, float a, float b) {
  switch (fx) {
    case Fx::Ping: {
      if (a < 0) { add(Sine, 1400, 1400, 0.26f, 45, 0, 2, 0.3f); return; }
      float k = nearness(a);
      float f = 1200.0f * powf(2.0f, k * 1.0f);
      add(Sine, f, f, 0.40f, 45, 0, 2, 0.3f);                     // bleep
      add(Sine, f * 0.75f, f * 0.75f, 0.36f, 60, 75, 2, 0.3f);    // bloop
      add(Square, f * 2.0f, f * 2.0f, 0.04f, 30, 0, 1, 0.3f);
      if (k > 0.6f) chatter(2, 160, 0.16f);                       // gets chatty when close
      break;
    }
    case Fx::Return: {
      float near = 1.0f - clamp01(a / 6.0f);
      bool moving = b > 0.5f;
      add(Sine, moving ? 3000 : 2400, moving ? 3600 : 2400, 0.20f + 0.12f * near, 22, 0, 1, 0.3f);
      break;
    }
    case Fx::NewMover:                                            // twin laser-style zaps
      for (int i = 0; i < 2; i++) {
        float t = i * 170.0f;
        add(Square, 2600, 260, 0.34f, 190, t, 1, 0.08f);
        add(Sine, 2650, 300, 0.30f, 190, t, 1, 0.08f);
        add(Noise, 0, 0, 0.12f, 30, t, 1, 0.1f);
      }
      break;
    case Fx::Lock:                                                // rising trill, then a happy chirp
      for (int i = 0; i < 6; i++) add(Sine, 1300 + i * 260.0f, 1500 + i * 260.0f, 0.30f, 35, i * 45.0f, 1, 0.4f);
      add(Sine, 1800, 3400, 0.36f, 120, 290, 2, 0.3f);
      add(Square, 3400, 3400, 0.10f, 60, 410, 1, 0.3f);
      break;
    case Fx::Boot:                                                // chatter, power-up whine, ready bleeps
      chatter(9, 0, 0.26f);
      add(Square, 180, 1600, 0.16f, 900, 650, 300, 0.6f);
      add(Sine, 180, 1600, 0.30f, 900, 650, 300, 0.6f);
      add(Sine, 1600, 1600, 0.36f, 80, 1600, 2, 0.4f);
      add(Sine, 2130, 2130, 0.36f, 160, 1700, 2, 0.1f);
      break;
    case Fx::LinkLost:                                            // power-down whine
      add(Sine, 1600, 140, 0.40f, 700, 0, 5, 0.2f);
      add(Square, 1600, 140, 0.12f, 700, 0, 5, 0.2f);
      add(Sine, 300, 260, 0.30f, 120, 720, 2, 0.2f);
      break;
    case Fx::Click:
      add(Sine, 2800, 3300, 0.22f, 22, 0, 1, 0.2f);
      break;
    case Fx::Tick:
      add(Noise, 0, 0, 0.40f, 4, 0, 0.2f, 0.1f);
      break;
  }
}

// ================================================================= SPECTRAL: ghost detector
// Warbling theremin-like sweeps, Geiger-style ticks, and an original spooky startup jingle.
void Synth::soundSpectral(Fx fx, float a, float b) {
  switch (fx) {
    case Fx::Ping: {
      if (a < 0) { add(Sine, 300, 340, 0.22f, 500, 0, 40, 0.05f, 5.0f, 0.03f); return; }
      float k = nearness(a);
      float f = 380.0f + 520.0f * k;
      add(Sine, f * 0.85f, f * 1.15f, 0.45f, 420, 0, 30, 0.04f, 6.0f + 8.0f * k, 0.04f + 0.06f * k);
      add(Tri, f * 2.0f, f * 2.3f, 0.07f, 300, 40, 30, 0.04f, 7.0f, 0.05f);
      break;
    }
    case Fx::Return: {
      bool moving = b > 0.5f;
      float near = 1.0f - clamp01(a / 6.0f);
      add(Sine, moving ? 1300 : 950, moving ? 700 : 520, 0.20f + 0.12f * near, 90, 0, 2, 0.05f);
      add(Noise, 0, 0, 0.18f, 4, 0, 0.2f, 0.1f);
      break;
    }
    case Fx::NewMover:                                            // "ooo-OOO" theremin swoop
      add(Sine, 500, 1400, 0.35f, 260, 0, 20, 0.2f, 12.0f, 0.06f);
      add(Sine, 1400, 900, 0.30f, 300, 260, 10, 0.1f, 9.0f, 0.05f);
      break;
    case Fx::Boot: {
      // Original jingle (about 2.6 s): bouncy minor bass line, a wobbly theremin melody on top,
      // finished with an organ chord stab and a ghostly whistle. Semitones from A4.
      static const float bass[] = {-31, -24, -28, -24, -31, -24, -26, -27};    // D2 A2 F2 A2 D2 A2 G2 F#2
      for (int i = 0; i < 8; i++) note(Square, bass[i], 0.22f, 150, i * 200.0f, 0.3f);
      static const float mel[]  = {-7, -4, 0, -1, -4, -7, -2, -3};             // D  F  A  G# F  D  G  F#
      static const float dur[]  = {300, 200, 300, 100, 200, 200, 200, 100};
      float t = 0;
      for (int i = 0; i < 8; i++) { note(Sine, mel[i] + 12, 0.34f, dur[i] * 1.6f, t, 0.3f, 0.025f); t += dur[i]; }
      static const float stab[] = {-7, -4, 0, 5};
      for (float sem : stab) note(Square, sem, 0.13f, 600, 1650, 0.05f);   // Dm(add4) stab
      note(Square, -31, 0.26f, 600, 1650, 0.05f);
      add(Sine, 900, 1900, 0.28f, 700, 1950, 120, 0.05f, 6.0f, 0.04f);       // ghostly whistle
      break;
    }
    case Fx::LinkLost:                                            // sad falling warble
      add(Sine, 700, 180, 0.40f, 800, 0, 20, 0.2f, 7.0f, 0.06f);
      break;
    case Fx::Click:
      add(Noise, 0, 0, 0.25f, 4, 0, 0.2f, 0.1f);
      add(Sine, 1500, 1200, 0.12f, 25, 0, 1, 0.2f);
      break;
    case Fx::Lock:
      add(Sine, 600, 1200, 0.30f, 200, 0, 10, 0.2f, 10.0f, 0.05f);
      break;
    case Fx::Tick:
      add(Noise, 0, 0, 0.45f, 4, 0, 0.2f, 0.1f);
      add(Square, 4200, 4200, 0.10f, 2, 0, 0.1f, 0.2f);
      break;
  }
}

void Synth::trigger(Fx fx, float a, float b) {
  switch (style_) {
    case SoundStyle::Targeting: soundTargeting(fx, a, b); break;
    case SoundStyle::Spectral:  soundSpectral(fx, a, b); break;
    default:                    soundTracker(fx, a, b); break;
  }
}

float Synth::osc(Voice& v) {
  float t = (float)v.pos / v.len;
  float f = v.f0 + (v.f1 - v.f0) * t;
  if (v.vibDepth > 0) f *= 1.0f + v.vibDepth * sinf(TWO_PI_F * v.vibHz * v.pos / sr_);
  v.phase += f / sr_;
  if (v.phase >= 1) v.phase -= 1;
  switch (v.wave) {
    case Sine:   return sinf(TWO_PI_F * v.phase);
    case Tri:    return 4.0f * fabsf(v.phase - 0.5f) - 1.0f;
    case Square: return v.phase < 0.5f ? 0.8f : -0.8f;
    case Noise:  noise_ = noise_ * 1664525u + 1013904223u; return (int32_t)noise_ / 2147483648.0f;
  }
  return 0;
}

void Synth::render(int16_t* out, int n) {
  for (int i = 0; i < n; i++) {
    float s = 0;
    for (auto& v : v_) {
      if (!v.on) continue;
      if (v.delay) { v.delay--; continue; }
      float env = (v.pos < v.attack) ? (float)v.pos / v.attack : 1.0f;
      if (v.decay != 0) env *= expf(v.decay * v.pos);
      s += osc(v) * env * v.amp;
      if (++v.pos >= v.len) v.on = false;
    }
    s *= vol_;
    s = s / sqrtf(1.0f + s * s);
    out[i] = (int16_t)(s * 30000.0f);
  }
}
