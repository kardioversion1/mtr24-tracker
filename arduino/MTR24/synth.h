#pragma once
// Tiny procedural synth for MTR-24 sound effects. Plain C++ (no Arduino) so the exact
// same code can render WAV previews on a PC (see tools/render_sounds.cpp).
//
// Every effect is built from a few short "voices": a waveform that glides from f0 to f1
// with a fast attack, an exponential decay and optional vibrato. No sample files.
// Each visual style has its own sound flavour (SoundStyle).

#include <stdint.h>

enum class Fx : uint8_t {
  Ping,        // main pulse/sweep. a = nearest range in metres (<0 = nothing tracked)
  Return,      // pulse hit a target. a = range m, b = 1 if moving
  NewMover,    // a target started moving
  Boot,        // power-on self test
  LinkLost,    // radar stopped talking
  Click,       // button / touch feedback
  Lock,        // TARGETING style: lock acquired on nearest target
  Tick,        // SPECTRAL style: one detector click (rate rises with field strength)
};

enum class SoundStyle : uint8_t { Tracker = 0, Targeting = 1, Spectral = 2 };

// Pulse interval tightens as the nearest target closes in: 1600 ms at >=4.5 m (or nothing),
// 650 ms at <=1 m. Shared by the screen (pulse animation) and the WAV preview tool.
inline uint32_t pulseIntervalMs(float nearest_m) {
  if (nearest_m < 0 || nearest_m >= 4.5f) return 1600;
  if (nearest_m <= 1.0f) return 650;
  return (uint32_t)(650 + (nearest_m - 1.0f) / 3.5f * 950);
}

class Synth {
public:
  explicit Synth(uint32_t sampleRate) : sr_(sampleRate) {}

  void trigger(Fx fx, float a = 0, float b = 0);
  // Render n mono samples (mixes all active voices). Call from one task only.
  void render(int16_t* out, int n);
  void setVolume(float v) { vol_ = v < 0 ? 0 : (v > 1 ? 1 : v); }
  void setStyle(SoundStyle s) { style_ = s; }
  SoundStyle style() const { return style_; }
  bool busy() const;

private:
  enum Wave : uint8_t { Sine, Tri, Square, Noise };
  struct Voice {
    bool     on = false;
    Wave     wave = Sine;
    float    f0 = 0, f1 = 0;       // Hz, linear glide over the voice's length
    float    amp = 0;
    uint32_t delay = 0;            // samples before it starts
    uint32_t len = 0;              // samples
    uint32_t attack = 1;           // samples
    float    decay = 0;            // exponential decay rate per sample (0 = flat)
    float    vibHz = 0, vibDepth = 0;   // vibrato (fractional pitch swing)
    uint32_t pos = 0;
    float    phase = 0;
  };
  static const int NV = 32;   // jingles schedule many notes at once
  Voice      v_[NV];
  uint32_t   sr_;
  float      vol_ = 0.7f;
  uint32_t   noise_ = 0x12345678;
  volatile SoundStyle style_ = SoundStyle::Tracker;

  void add(Wave w, float f0, float f1, float amp, float ms, float delayMs = 0,
           float attackMs = 3, float decayTo = 0.02f, float vibHz = 0, float vibDepth = 0);
  float osc(Voice& v);
  uint32_t rng_ = 0xC0FFEE;     // for computer chatter (audio task only)
  float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return (rng_ >> 8) / 16777216.0f; }
  void note(Wave w, float semis, float amp, float ms, float at, float decayTo = 0.2f, float vib = 0);
  void chatter(int n, float startMs, float amp);
  void soundTracker(Fx fx, float a, float b);
  void soundTargeting(Fx fx, float a, float b);
  void soundSpectral(Fx fx, float a, float b);
};
