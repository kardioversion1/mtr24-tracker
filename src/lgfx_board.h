#pragma once
// LovyanGFX setup for the ESP32-S3 display boards (ST7796S 4.0" or ILI9341V 2.8").
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class LGFX : public lgfx::LGFX_Device {
#if defined(LCD_ST7796)
  lgfx::Panel_ST7796  panel_;
#else
  lgfx::Panel_ILI9341 panel_;
#endif
  lgfx::Bus_SPI       bus_;
  lgfx::Light_PWM     light_;

public:
  LGFX() {
    {
      auto cfg = bus_.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = LCD_SPI_HZ;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = LCD_SCK;
      cfg.pin_mosi    = LCD_MOSI;
      cfg.pin_miso    = LCD_MISO;
      cfg.pin_dc      = LCD_DC;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg = panel_.config();
      cfg.pin_cs        = LCD_CS;
      cfg.pin_rst       = LCD_RST;
      cfg.pin_busy      = -1;
      cfg.panel_width   = LCD_NATIVE_W;
      cfg.panel_height  = LCD_NATIVE_H;
      cfg.memory_width  = LCD_NATIVE_W;
      cfg.memory_height = LCD_NATIVE_H;
      cfg.offset_x      = 0;
      cfg.offset_y      = 0;
      cfg.offset_rotation = 0;
      cfg.readable      = true;
      cfg.invert        = LCD_INVERT;
      cfg.rgb_order     = false;
      cfg.dlen_16bit    = false;
      cfg.bus_shared    = false;
      panel_.config(cfg);
    }
    {
      auto cfg = light_.config();
      cfg.pin_bl      = LCD_BL;
      cfg.invert      = false;
      cfg.freq        = 44100;
      cfg.pwm_channel = 7;
      light_.config(cfg);
      panel_.setLight(&light_);
    }
    setPanel(&panel_);
  }
};
