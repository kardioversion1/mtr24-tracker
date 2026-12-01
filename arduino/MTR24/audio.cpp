#include "audio.h"
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "config.h"

#if AUDIO_SWAP_DATA
  #define AUDIO_DOUT AUDIO_DIN_RAW
  #define AUDIO_DIN  AUDIO_DOUT_RAW
#else
  #define AUDIO_DOUT AUDIO_DOUT_RAW
  #define AUDIO_DIN  AUDIO_DIN_RAW
#endif

namespace {
  struct Ev { Fx fx; float a, b; };
  I2SClass      i2s;
  QueueHandle_t q = nullptr;
  Synth         synth(AUDIO_RATE);
  uint8_t       codecAddr = 0;
  volatile bool isMuted = false;
  bool          isOk = false;

  bool wr(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(codecAddr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
  }

  // ES8311 as I2S slave, MCLK = 256 x fs from the ESP, 16-bit Philips I2S, DAC only.
  bool codecInit() {
    for (uint8_t a : {0x18, 0x19}) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) { codecAddr = a; break; }
    }
    if (!codecAddr) return false;

    wr(0x00, 0x1F); delay(20);            // reset
    wr(0x00, 0x00);
    wr(0x00, 0x80);                       // power on, slave mode
    wr(0x01, 0x3F);                       // clocks on, MCLK from pin
    wr(0x02, 0x00);                       // pre-div 1, mult 1  (4.096 MHz MCLK @ 16 kHz)
    wr(0x03, 0x10);                       // single speed, ADC OSR
    wr(0x04, 0x10);                       // DAC OSR
    wr(0x05, 0x00);                       // ADC/DAC clock dividers = 1
    wr(0x06, 0x03);                       // BCLK divider (unused as slave)
    wr(0x07, 0x00);                       // LRCK divider high
    wr(0x08, 0xFF);                       // LRCK divider low  (256)
    wr(0x09, 0x0C);                       // serial data in:  I2S, 16-bit
    wr(0x0A, 0x0C);                       // serial data out: I2S, 16-bit
    wr(0x0B, 0x00);
    wr(0x0C, 0x00);
    wr(0x10, 0x1F);
    wr(0x11, 0x7F);
    wr(0x0D, 0x01);                       // power up analog
    wr(0x0E, 0x02);
    wr(0x12, 0x00);                       // power up DAC
    wr(0x13, 0x10);                       // enable output driver
    wr(0x1C, 0x6A);
    wr(0x37, 0x08);                       // DAC: bypass EQ, ramp
    wr(0x32, CODEC_DAC_VOL);              // DAC volume
    wr(0x31, 0x00);                       // unmute DAC
    return true;
  }

  void task(void*) {
    static int16_t mono[256];
    static int16_t stereo[512];
    Ev e;
    for (;;) {
      while (xQueueReceive(q, &e, 0) == pdTRUE)
        if (!isMuted) synth.trigger(e.fx, e.a, e.b);
      synth.render(mono, 256);
      for (int i = 0; i < 256; i++) stereo[2 * i] = stereo[2 * i + 1] = isMuted ? 0 : mono[i];
      i2s.write((uint8_t*)stereo, sizeof stereo);   // blocks until DMA has room: paces the loop
    }
  }
}

namespace Audio {
  bool begin() {
#if !AUDIO_ENABLED
    return false;
#else
    pinMode(AUDIO_PA_EN, OUTPUT);
    digitalWrite(AUDIO_PA_EN, HIGH);      // amp off while we set up (no pop)
    // I2C bus (shared with the touch controller) is started by main before this.

    i2s.setPins(AUDIO_BCLK, AUDIO_WS, AUDIO_DOUT, AUDIO_DIN, AUDIO_MCLK);
    if (!i2s.begin(I2S_MODE_STD, AUDIO_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
      Serial.println("audio: I2S start failed");
      return false;
    }
    delay(10);                            // let MCLK settle before talking to the codec
    if (!codecInit()) {
      Serial.println("audio: ES8311 not found on I2C, sound disabled");
      return false;
    }
    Serial.printf("audio: ES8311 at 0x%02X, DOUT=%d\n", codecAddr, AUDIO_DOUT);
    q = xQueueCreate(16, sizeof(Ev));
    xTaskCreatePinnedToCore(task, "audio", 4096, nullptr, 5, nullptr, 0);
    delay(20);
    digitalWrite(AUDIO_PA_EN, LOW);       // amp on
    isOk = true;
    return true;
#endif
  }

  void play(Fx fx, float a, float b) {
    if (!q) return;
    Ev e{fx, a, b};
    xQueueSend(q, &e, 0);                 // drop if full rather than block the UI
  }

  void setMuted(bool m) {
    isMuted = m;
    if (isOk) digitalWrite(AUDIO_PA_EN, m ? HIGH : LOW);
  }
  bool muted() { return isMuted; }
  void setVolume(float v) { synth.setVolume(v); }
  void setStyle(SoundStyle s) { synth.setStyle(s); }
  bool ok() { return isOk; }
}
