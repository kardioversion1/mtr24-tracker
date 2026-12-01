#pragma once
// Sound output: ES8311 codec over I2C for setup, I2S for samples, synth running in its own
// FreeRTOS task on core 0 so audio never stalls the screen (and vice versa).
#include "synth.h"

namespace Audio {
  bool begin();                               // false if the codec didn't answer (sound disabled)
  void play(Fx fx, float a = 0, float b = 0); // safe to call from anywhere, never blocks
  void setMuted(bool m);
  bool muted();
  void setVolume(float v);                    // 0..1
  void setStyle(SoundStyle s);
  bool ok();
}
