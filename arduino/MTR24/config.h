#pragma once
// ---------------------------------------------------------------------------
// MTR-24 configuration. Everything board-specific lives here.
//
// Supported boards (pick with a build flag in platformio.ini):
//   BOARD_ES3C40P  Hosyond / LCDWIKI 4.0" ESP32-S3, ST7796S 480x320   (default)
//   BOARD_ES3C28P  LCDWIKI / Freenove 2.8" ESP32-S3, ILI9341V 320x240
// Both boards share the same GPIO map; only the panel differs.
// ---------------------------------------------------------------------------

#if !defined(BOARD_ES3C28P) && !defined(BOARD_ES3C40P)
#define BOARD_ES3C40P
#endif

// ---- Display (SPI) ----
#define LCD_SCK        12
#define LCD_MOSI       11
#define LCD_MISO       13
#define LCD_CS         10
#define LCD_DC         46
#define LCD_RST        -1      // tied to the ESP32 reset line
#define LCD_BL         45
#define LCD_INVERT     true    // IPS panels usually need this; set false if colours look like a negative
#define LCD_ROTATION   1       // 1 or 3 = landscape. Use the other one if the image is upside down.

#if defined(BOARD_ES3C40P)
  #define LCD_ST7796
  #define LCD_NATIVE_W   320
  #define LCD_NATIVE_H   480
  #define LCD_SPI_HZ     80000000   // users report 80 MHz works on this panel; drop to 40000000 if you see garbage
#else
  #define LCD_ILI9341
  #define LCD_NATIVE_W   240
  #define LCD_NATIVE_H   320
  #define LCD_SPI_HZ     40000000
#endif

// ---- Radar (HLK-LD2450, 256000 baud) ----
// Radar TX -> ESP GPIO44 (U0RXD), Radar RX -> ESP GPIO43 (U0TXD). Radar VCC -> 5V, GND -> GND.
#define RADAR_RX_PIN   44
#define RADAR_TX_PIN   43
#define RADAR_BAUD     256000

// ---- Inputs / misc ----
#define BUTTON_PIN     0       // BOOT button: short press = pulse/sweep, long press = green/amber
#define BATT_ADC_PIN   9
#define BATT_DIVIDER   2.0f    // board's resistor divider ratio. Check against a multimeter and adjust.
#define BATT_EMPTY_V   3.30f
#define BATT_FULL_V    4.15f

// ---- Audio (ES8311 codec + onboard amp, speaker on the 2-pin "horn" socket) ----
#define AUDIO_ENABLED   1
#define AUDIO_RATE      16000
#define AUDIO_MCLK      4
#define AUDIO_BCLK      5
#define AUDIO_WS        7
// The LCDWIKI pages list the data pins differently per board. If you get silence,
// set AUDIO_SWAP_DATA to 1 and reflash.
#if defined(BOARD_ES3C40P)
  // Confirmed on hardware (audio test, config 2): ESP32 sends speaker data on IO8.
  // The manual's "I2S_DO = IO6" is named from the audio chip's side.
  #define AUDIO_DOUT_RAW 8
  #define AUDIO_DIN_RAW  6
#else
  #define AUDIO_DOUT_RAW 8
  #define AUDIO_DIN_RAW  6
#endif
#define AUDIO_SWAP_DATA 0
#define AUDIO_PA_EN     1      // amplifier enable, active LOW
#define CODEC_SDA       16     // shared with the touch controller
#define CODEC_SCL       15
#define CODEC_DAC_VOL   0xC5   // ES8311 DAC volume: 0xBF = 0 dB, each step +0.5 dB, max 0xFF.
                               // On-screen VOLUME (0-10) scales below this ceiling.

// ---- Touch (FT6336U, shares the I2C bus with the audio codec) ----
#define TOUCH_ENABLED   1
#define TOUCH_RST       18
#define TOUCH_INT       17
#define TOUCH_ADDR      0x38
// Raw touch is in the panel's native portrait orientation. These map it onto the landscape
// screen. If taps land in the wrong place, the serial monitor prints raw + mapped coordinates
// on every tap: flip these until they match.
#define TOUCH_SWAP_XY   1
#define TOUCH_INVERT_X  0
#define TOUCH_INVERT_Y  1

// ---- On-board RGB LED (flashes in the style colour on each target ping) ----
#define LED_ENABLED     1
#define RGB_LED_PIN     42
#define LED_MAX         0.25f  // 0..1 peak brightness

// ---- Tracker behaviour ----
// Range, scan mode, colours, volume, brightness and mirroring are now in the on-screen
// settings menu (saved to flash). Tap the screen, or short-press BOOT, to open it.
#define SECTOR_HALF_DEG     60     // radar sees +/-60 degrees
#define MOVING_SPEED_CMS    5      // |speed| at or above this counts as moving
#define TRACK_HOLD_MS       600    // keep a lost target this long before dropping it
#define RADAR_TIMEOUT_MS    2000   // no frames for this long = "RADAR LINK LOST"

// ---- Look ----
// Pulse interval speeds up as targets close in: see pulseIntervalMs() in src/synth.h.
#define SWEEP_PERIOD_MS     1500   // one side-to-side sweep per period
#define BLIP_FADE_MS        1400   // how long a painted blip takes to fade out

// 1 = demo with fake targets (no radar needed), 0 = real radar
#ifndef DEMO_MODE
#define DEMO_MODE 0
#endif
