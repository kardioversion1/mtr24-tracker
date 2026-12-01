// Renders an 8-second "someone walks up to you" clip in each style's sound flavour.
// Build: g++ -std=c++17 -O2 -I../src render_styles.cpp ../src/synth.cpp -o render_styles && ./render_styles out/
#include "synth.h"
#include <cstdio>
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

int main(int argc, char** argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  const char* names[] = {"tracker", "targeting", "spectral"};
  for (int st = 0; st < 3; st++) {
    Synth syn(SR);
    syn.setVolume(0.8f);
    syn.setStyle((SoundStyle)st);
    std::vector<int16_t> out;
    int16_t buf[160];
    uint32_t nextPulse = 0;
    float tickAcc = 0, level = 0;
    bool locked = false, announced = false;
    uint32_t rng = 12345;
    for (uint32_t t = 0; t < 9000; t += 10) {
      float walker = t < 1200 ? -1 : fmaxf(6.0f - (t - 1200) / 1000.0f * 0.75f, 0.8f);
      if (walker > 0 && !announced) { syn.trigger(Fx::NewMover); announced = true; }
      if (st == 1 && walker > 0 && !locked && t > 2600) { syn.trigger(Fx::Lock); locked = true; }
      if (t >= nextPulse) {
        syn.trigger(Fx::Ping, walker);
        if (walker > 0) syn.trigger(Fx::Return, walker, 1);
        nextPulse = t + pulseIntervalMs(walker);
      }
      if (st == 2) {     // detector clicks, as the SPECTRAL screen schedules them
        float target = walker > 0 ? powf(1.0f - fminf(fmaxf((walker - 0.5f) / 5.5f, 0), 1), 0.8f) : 0;
        level += (target - level) * 0.05f;
        float rate = walker > 0 ? 1.0f + level * level * 26.0f : 0.5f;
        tickAcc += 0.01f * rate;
        while (tickAcc >= 1.0f) { rng = rng * 1664525u + 1013904223u; tickAcc -= 0.6f + 0.8f * ((rng >> 8) / 16777216.0f); syn.trigger(Fx::Tick); }
      }
      syn.render(buf, 160);
      out.insert(out.end(), buf, buf + 160);
    }
    writeWav(dir + "/style_" + names[st] + ".wav", out);
    // startup, new-mover and link-lost sounds on their own, with gaps
    Synth s2(SR); s2.setVolume(0.8f); s2.setStyle((SoundStyle)st);
    std::vector<int16_t> o2;
    const Fx fxs[] = {Fx::Boot, Fx::NewMover, Fx::Lock, Fx::LinkLost};
    for (Fx fx : fxs) {
      if (fx == Fx::Lock && st != 1) continue;
      s2.trigger(fx);
      while (s2.busy()) { s2.render(buf, 160); o2.insert(o2.end(), buf, buf + 160); }
      o2.resize(o2.size() + SR * 6 / 10, 0);
    }
    writeWav(dir + "/style_" + names[st] + "_alerts.wav", o2);
  }
  printf("wrote style clips to %s\n", dir.c_str());
}
