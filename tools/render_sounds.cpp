// Renders every MTR-24 sound effect to WAV on a PC, using the same synth code as the firmware.
// Build: g++ -std=c++17 -O2 -I../src render_sounds.cpp ../src/synth.cpp -o render && ./render out/
#include "synth.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <cmath>

static const uint32_t SR = 16000;

static void writeWav(const std::string& path, const std::vector<int16_t>& s) {
  FILE* f = fopen(path.c_str(), "wb");
  uint32_t dataBytes = s.size() * 2, riff = 36 + dataBytes, fmtLen = 16, rate = SR, byteRate = SR * 2;
  uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  fwrite(&fmtLen, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
  fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f); fwrite(s.data(), 2, s.size(), f);
  fclose(f);
}

static std::vector<int16_t> one(Fx fx, float a = 0, float b = 0, float tailMs = 150) {
  Synth syn(SR);
  syn.trigger(fx, a, b);
  std::vector<int16_t> out;
  int16_t buf[256];
  while (syn.busy()) { syn.render(buf, 256); out.insert(out.end(), buf, buf + 256); }
  out.resize(out.size() + SR * tailMs / 1000, 0);
  return out;
}

// A 14 s scene: nothing at first, someone appears at 6 m and walks right up to 0.8 m,
// a second person stands still at 3 m, then the radar link drops at the end.
static std::vector<int16_t> scene() {
  Synth syn(SR);
  std::vector<int16_t> out;
  int16_t buf[160];                      // 10 ms blocks
  uint32_t nextPulse = 0, t = 0;
  bool announced = false, lost = false;
  struct P { uint32_t at; float r, mv; };
  std::vector<P> pending;
  for (; t < 14000; t += 10) {
    float walker = (t < 2500) ? -1 : fmaxf(6.0f - (t - 2500) / 1000.0f * 0.55f, 0.8f);
    float still = (t > 5000) ? 3.0f : -1;
    float nearest = -1;
    if (walker > 0) nearest = walker;
    if (still > 0 && (nearest < 0 || still < nearest)) nearest = still;
    if (walker > 0 && !announced) { syn.trigger(Fx::NewMover); announced = true; }
    if (t >= 13000 && !lost) { syn.trigger(Fx::LinkLost); lost = true; }
    if (t >= nextPulse && !lost) {
      syn.trigger(Fx::Ping, nearest);
      uint32_t iv = pulseIntervalMs(nearest);
      // Wavefront reaches each target partway through the interval (6 m = full interval).
      if (walker > 0) pending.push_back({t + (uint32_t)(walker / 6.0f * iv), walker, 1});
      if (still > 0)  pending.push_back({t + (uint32_t)(still / 6.0f * iv), still, 0});
      nextPulse = t + iv;
    }
    for (size_t i = 0; i < pending.size();)
      if (t >= pending[i].at) { syn.trigger(Fx::Return, pending[i].r, pending[i].mv); pending.erase(pending.begin() + i); }
      else i++;
    syn.render(buf, 160);
    out.insert(out.end(), buf, buf + 160);
  }
  out.resize(out.size() + SR / 2, 0);
  return out;
}

int main(int argc, char** argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  if (dir.back() != '/') dir += '/';
  writeWav(dir + "01_boot.wav", one(Fx::Boot));
  writeWav(dir + "02_ping_searching.wav", one(Fx::Ping, -1));
  writeWav(dir + "03_ping_6m.wav", one(Fx::Ping, 6.0f));
  writeWav(dir + "04_ping_3m.wav", one(Fx::Ping, 3.0f));
  writeWav(dir + "05_ping_1m.wav", one(Fx::Ping, 1.0f));
  writeWav(dir + "06_return_moving.wav", one(Fx::Return, 2.0f, 1));
  writeWav(dir + "07_return_still.wav", one(Fx::Return, 2.0f, 0));
  writeWav(dir + "08_new_mover.wav", one(Fx::NewMover));
  writeWav(dir + "09_link_lost.wav", one(Fx::LinkLost));
  writeWav(dir + "10_click.wav", one(Fx::Click));
  writeWav(dir + "00_scene_someone_approaches.wav", scene());
  printf("wrote WAVs to %s\n", dir.c_str());
}
