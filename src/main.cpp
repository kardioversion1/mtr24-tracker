// MTR-24 motion tracker — main loop.
//
// Radar frames arrive ~10 Hz on Serial1; the screen redraws as fast as SPI allows.
// Input: tap the gear (bottom-left) or short-press BOOT for the settings menu.
//   Outside the menu:  BOOT short = open menu, hold 0.6-2 s = next style, hold >2 s = mute.
//   Inside the menu:   tap < / > (or the value);  BOOT short = next row, hold = change, hold >2 s = close.

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <math.h>
#include "config.h"
#include "lgfx_board.h"
#include "ld2450.h"
#include "tracker.h"
#include "scan.h"
#include "theme.h"
#include "menu.h"
#include "settings.h"
#include "audio.h"
#include "touch.h"

static LGFX         lcd;
static LGFX_Sprite  canvas(&lcd);
static LD2450Parser parser;
static Tracker      tracker(TRACK_HOLD_MS, MOVING_SPEED_CMS, false);
static ScanEngine   scan;
static Menu         menu;
static Settings     cfg;
static Preferences  prefs;
static Touch        touch;
static Theme*       theme = nullptr;
static uint32_t     lastFrameMs = 0, lastMoverSoundMs = 0, lastInputMs = 0, lastDrawMs = 0;
static bool         linked = true;
static int          batteryPct = -1;
static float        ledLevel = 0;
static GhostLearner learner;
static uint32_t     learnUntil = 0;          // non-zero while learning ghost spots
static int          radarSingle = -1;        // mode last sent to the radar (-1 = not yet)
static const uint32_t LEARN_MS = 5000;

static void radarSetMode(bool single);

// ------------------------------------------------------------------ settings
static void applySettings() {
  theme = themeAt(cfg.theme);
  if (cfg.color >= theme->colorCount()) cfg.color = 0;
  theme->setColor(cfg.color);
  Audio::setStyle(theme->soundStyle());
  Audio::setVolume(cfg.volume / 10.0f);
  Audio::setMuted(cfg.muted);
  lcd.setBrightness(25 + (cfg.bright - 1) * 230 / 9);
  tracker.setMirror(cfg.mirror);
  tracker.setFilter(cfg.filter);
  tracker.setGhostSpots(cfg.ghostX, cfg.ghostY, cfg.ghostN);
  if (!DEMO_MODE && radarSingle >= 0 && radarSingle != cfg.single) radarSetMode(cfg.single);
}

static void loadSettings() {
  Settings s;
  size_t n = prefs.getBytesLength("cfg");
  if (n == sizeof(Settings)) {
    prefs.getBytes("cfg", &s, sizeof s);
    if (s.version == Settings().version) cfg = s;
  } else if (n == 9) {                 // v0.3.x layout: keep style/colour/volume etc, radar fields default
    uint8_t old[9];
    prefs.getBytes("cfg", old, 9);
    if (old[8] == 2) { memcpy(&s, old, 8); cfg = s; }
  }
}

static void saveSettings() { prefs.putBytes("cfg", &cfg, sizeof cfg); }

// ------------------------------------------------------------------ sounds / LED
static void announceMovers(int n, uint32_t now) {
  if (n > 0 && now - lastMoverSoundMs > 1500) { Audio::play(Fx::NewMover); lastMoverSoundMs = now; }
}

static void ledUpdate(uint32_t dt) {
#if LED_ENABLED
  static int lastR = -1, lastG = -1, lastB = -1;
  ledLevel = fmaxf(0, ledLevel - dt / 450.0f);
  uint32_t c = theme ? theme->palette().hi : 0;
  float k = ledLevel * LED_MAX;
  int r = (int)(((c >> 16) & 0xFF) * k), g = (int)(((c >> 8) & 0xFF) * k), b = (int)((c & 0xFF) * k);
  if (r != lastR || g != lastG || b != lastB) {
    rgbLedWrite(RGB_LED_PIN, r, g, b);
    lastR = r; lastG = g; lastB = b;
  }
#endif
}

// ------------------------------------------------------------------ radar
static void radarSend(const uint8_t* cmd, size_t n) {
  Serial1.write(cmd, n);
  Serial1.flush();
  delay(60);
  while (Serial1.available()) Serial1.read();   // discard the ACK
}

// Single-target mode makes the radar report only its strongest return, which drops
// most multipath ghosts (at the cost of only tracking one person).
static void radarSetMode(bool single) {
  radarSend(LD2450_CMD_ENABLE_CFG, sizeof LD2450_CMD_ENABLE_CFG);
  if (single) radarSend(LD2450_CMD_SINGLE_TARGET, sizeof LD2450_CMD_SINGLE_TARGET);
  else        radarSend(LD2450_CMD_MULTI_TARGET, sizeof LD2450_CMD_MULTI_TARGET);
  radarSend(LD2450_CMD_END_CFG, sizeof LD2450_CMD_END_CFG);
  radarSingle = single;
}

static void radarBegin() {
  Serial1.setRxBufferSize(1024);
  Serial1.begin(RADAR_BAUD, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
  delay(100);
  radarSetMode(cfg.single);
}

// Ghost-spot learning: collect every raw detection for LEARN_MS, then keep the clusters
// that showed up most. The user aims at an empty area and stays behind the device.
static void learnFeed() {
  if (!learnUntil) return;
  for (int i = 0; i < tracker.rawN; i++) learner.add(tracker.rawX[i], tracker.rawY[i]);
}

static void learnPoll(uint32_t now) {
  if (!learnUntil) { menu.learnLeft = -1; return; }
  if ((int32_t)(now - learnUntil) < 0) { menu.learnLeft = (learnUntil - now) / 1000 + 1; return; }
  learnUntil = 0;
  menu.learnLeft = -1;
  cfg.ghostN = (uint8_t)learner.result(cfg.ghostX, cfg.ghostY);
  applySettings();
  saveSettings();
  Audio::play(Fx::Lock);
  Serial.printf("ghost spots learned: %d\n", cfg.ghostN);
  for (int i = 0; i < cfg.ghostN; i++) Serial.printf("  x %d  y %d mm\n", cfg.ghostX[i], cfg.ghostY[i]);
}

static void radarPoll(uint32_t now) {
  RadarFrame f;
  while (Serial1.available()) {
    if (parser.feed((uint8_t)Serial1.read(), f)) {
      lastFrameMs = now;
      announceMovers(tracker.update(f, now), now);
      learnFeed();
    }
  }
}

// Three fake people wandering around the fan, one standing still.
static void demoPoll(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 100) return;
  last = now;
  float t = now / 1000.0f;
  RadarFrame f;
  auto set = [&](int i, float ang_deg, float r_mm, float vr_cms) {
    float a = ang_deg * (float)M_PI / 180.0f;
    f.t[i].x_mm = (int16_t)(sinf(a) * r_mm);
    f.t[i].y_mm = (int16_t)(cosf(a) * r_mm);
    f.t[i].speed_cms = (int16_t)vr_cms;
    f.t[i].valid = true;
  };
  set(0, -35 + 25 * sinf(t * 0.35f), 3800 + 1500 * sinf(t * 0.22f), 33 * cosf(t * 0.22f));
  set(1, 18, 2300, 0);
  set(2, 40 * sinf(t * 0.5f + 1.0f), 5200 - 900 * sinf(t * 0.3f), -27 * cosf(t * 0.3f));
  f.t[2].valid = fmodf(t, 14.0f) < 11.0f;
  lastFrameMs = now;
  announceMovers(tracker.update(f, now), now);
  learnFeed();
}

// ------------------------------------------------------------------ battery
static void batteryPoll(uint32_t now) {
  static uint32_t last = 0;
  static float v = -1;
  if (now - last < 1000 && v >= 0) return;
  last = now;
  float raw = analogReadMilliVolts(BATT_ADC_PIN) * BATT_DIVIDER / 1000.0f;
  if (raw < 2.5f) { batteryPct = -1; return; }
  v = (v < 0) ? raw : v * 0.8f + raw * 0.2f;
  float pct = (v - BATT_EMPTY_V) / (BATT_FULL_V - BATT_EMPTY_V) * 100.0f;
  batteryPct = (int)fminf(fmaxf(pct, 0), 100);
}

// ------------------------------------------------------------------ input
enum class Btn : uint8_t { None, Short, Long, VeryLong };

static Btn buttonPoll(uint32_t now) {
  static bool down = false;
  static uint32_t downAt = 0;
  bool pressed = digitalRead(BUTTON_PIN) == LOW;
  if (pressed && !down) { down = true; downAt = now; }
  if (!pressed && down) {
    down = false;
    uint32_t held = now - downAt;
    if (held < 30) return Btn::None;
    if (held < 600) return Btn::Short;
    if (held < 2000) return Btn::Long;
    return Btn::VeryLong;
  }
  return Btn::None;
}

static void closeMenu() { menu.close(); saveSettings(); }

static void handleInput(uint32_t now) {
  int tx, ty;
  bool tap = touch.tapped(tx, ty);
  Btn b = buttonPoll(now);
  if (!tap && b == Btn::None) {
    if (menu.isOpen() && !learnUntil && now - lastInputMs > 20000) closeMenu();   // idle timeout
    return;
  }
  // Outside the menu, only a tap on the gear counts (taps elsewhere are ignored).
  if (tap && !menu.isOpen() && !gfx::gearHit(canvas, tx, ty)) tap = false;
  if (!tap && b == Btn::None) return;
  lastInputMs = now;
  Audio::play(Fx::Click);

  if (menu.isOpen()) {
    MenuAction a = MenuAction::None;
    if (tap) a = menu.tap(tx, ty, cfg, canvas.width(), canvas.height());
    else if (b == Btn::Short) a = menu.nextRow();
    else if (b == Btn::Long) a = menu.stepSelected(cfg);
    else if (b == Btn::VeryLong) a = MenuAction::Close;
    if (a == MenuAction::Changed) applySettings();
    if (a == MenuAction::LearnGhosts && !learnUntil) { learner.reset(); learnUntil = (now + LEARN_MS) | 1; }
    if (a == MenuAction::ClearGhosts) { learnUntil = 0; cfg.ghostN = 0; applySettings(); saveSettings(); }
    if (a == MenuAction::Close) closeMenu();
  } else {
    if (tap || b == Btn::Short) menu.open();
    else if (b == Btn::Long) { cfg.theme = (cfg.theme + 1) % themeCount(); cfg.color = 0; applySettings(); saveSettings(); }
    else if (b == Btn::VeryLong) { cfg.muted ^= 1; applySettings(); saveSettings(); }
  }
}

// ------------------------------------------------------------------ boot screen
static void bootScreen() {
  const Palette& p = theme->palette();
  static const char* lines[] = {"MTR-24 MOTION TRACKER", "", "SELF TEST ........", "  DISPLAY ...... OK",
                                "  RADAR LINK ... OK", "  SECTOR 120 DEG", "", "ARMED"};
  float s = canvas.width() / 480.0f;
  for (int i = 0; i < 8; i++) {
    canvas.fillScreen((uint32_t)p.bg);
    for (int j = 0; j <= i; j++)
      gfx::text(canvas, lines[j], (int)(28 * s), (int)(40 * s) + j * (int)(28 * s),
                s > 0.8f ? (const lgfx::IFont*)&fonts::DejaVu18 : &fonts::DejaVu12,
                j == 7 ? p.hi : p.mid, textdatum_t::top_left);
    gfx::scanlines(canvas, p.bg);
    canvas.pushSprite(&lcd, 0, 0);
    delay(i == 2 ? 450 : 160);
  }
  delay(400);
}

// ------------------------------------------------------------------ setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  analogReadResolution(12);

  lcd.init();
  lcd.setRotation(LCD_ROTATION);
  lcd.fillScreen(TFT_BLACK);

  // Full-colour frame buffer in PSRAM (480x320x2 = 300 KB); 8-bit fallback if it won't fit.
  canvas.setPsram(psramFound());
  canvas.setColorDepth(16);
  if (!canvas.createSprite(lcd.width(), lcd.height())) {
    canvas.setColorDepth(8);
    if (!canvas.createSprite(lcd.width(), lcd.height())) {
      lcd.setTextColor(TFT_RED);
      lcd.drawString("Frame buffer alloc failed", 10, 10);
      Serial.println("Frame buffer alloc failed - check PSRAM setting");
      while (true) delay(1000);
    }
  }

  prefs.begin("mtr24", false);
  loadSettings();

  Wire.begin(CODEC_SDA, CODEC_SCL, 400000);     // shared: audio codec + touch
  Audio::begin();
  touch.begin(lcd.width(), lcd.height());
  applySettings();

  scan.hooks.onPulse = [](float m) { Audio::play(Fx::Ping, m); };
  scan.hooks.onBlip  = [](float r, bool moving) { Audio::play(Fx::Return, r, moving ? 1 : 0); ledLevel = 1.0f; };
  for (int i = 0; i < themeCount(); i++) themeAt(i)->events.sound = [](Fx fx, float a, float b) { Audio::play(fx, a, b); };

  if (!DEMO_MODE) radarBegin();
  Audio::play(Fx::Boot);
  bootScreen();
  lastFrameMs = lastDrawMs = millis();
  Serial.printf("MTR-24 up: %dx%d, PSRAM %s, touch %s, style %s\n", (int)lcd.width(), (int)lcd.height(),
                psramFound() ? "yes" : "no", touch.ok() ? "yes" : "no", theme->name());
}

void loop() {
  uint32_t now = millis();

  if (DEMO_MODE) demoPoll(now);
  else           radarPoll(now);
  tracker.expire(now);
  learnPoll(now);
  batteryPoll(now);
  handleInput(now);

  bool nowLinked = DEMO_MODE || (now - lastFrameMs) < RADAR_TIMEOUT_MS;
  static uint32_t lostSoundAt = 0;
  if (!nowLinked && (linked || now - lostSoundAt > 10000)) { Audio::play(Fx::LinkLost); lostSoundAt = now; }
  linked = nowLinked;

  scan.update(tracker, now, scanMode(cfg), rangeMm(cfg));

  uint32_t dt = now - lastDrawMs;
  if (dt > 100) dt = 100;
  lastDrawMs = now;
  if (menu.isOpen()) {
    menu.draw(canvas, cfg, *theme, now);
  } else {
    FrameCtx f{&tracker, &scan, now, dt, rangeMm(cfg), linked, (bool)DEMO_MODE, (bool)cfg.muted, batteryPct};
    theme->draw(canvas, f);
    float gx, gy, gr;
    gfx::gearPos(canvas, gx, gy, gr);
    gfx::gear(canvas, gx, gy, gr, theme->palette().mid, theme->palette().bg);
  }
  canvas.pushSprite(&lcd, 0, 0);
  ledUpdate(dt);

  static uint32_t frames = 0, fpsAt = 0;
  frames++;
  if (now - fpsAt >= 5000) {
    Serial.printf("fps %.1f  targets %d  moving %d  filtered %d  style %s\n", frames * 1000.0f / (now - fpsAt),
                  tracker.count(), tracker.movingCount(), tracker.hiddenCount(), theme->name());
    frames = 0; fpsAt = now;
  }
}
