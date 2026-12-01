// Renders real screenshots of every style (and the settings menu) on a PC, using the exact
// firmware drawing code. Simulates three walkers so the scan engine paints blips.
//
// Build: see tools/build_preview.sh     Output: PPM files in the given directory.
#include <stdio.h>
#include <math.h>
#include <string>
#include "../src/theme.h"
#include "../src/tracker.h"
#include "../src/scan.h"
#include "../src/settings.h"
#include "../src/menu.h"

static void savePPM(Canvas& c, const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", c.width(), c.height());
  for (int y = 0; y < c.height(); y++)
    for (int x = 0; x < c.width(); x++) {
      auto px = c.readPixelRGB(x, y);
      unsigned char rgb[3] = {px.r, px.g, px.b};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
}

static RadarFrame walkers(float t) {
  RadarFrame f;
  auto set = [&](int i, float ang, float r, float v) {
    float a = ang * 0.0174533f;
    f.t[i].x_mm = (int16_t)(sinf(a) * r); f.t[i].y_mm = (int16_t)(cosf(a) * r);
    f.t[i].speed_cms = (int16_t)v; f.t[i].valid = true;
  };
  set(0, -30 + 20 * sinf(t * 0.35f), 2400 + 600 * sinf(t * 0.22f), 30);   // moving, close-ish
  set(1, 22, 3600, 0);                                                   // standing still
  set(2, 35 * sinf(t * 0.5f + 1), 5000 - 500 * sinf(t * 0.3f), -25);     // moving, far
  return f;
}

static void run(Canvas& c, Theme* th, ScanMode mode, float endT, const std::string& out, bool linked = true) {
  Tracker tr(600, 5, false);
  ScanEngine sc;
  uint32_t now = 0;
  for (float t = 0; t <= endT; t += 0.033f) {
    now = (uint32_t)(t * 1000) + 1;
    tr.update(walkers(t), now);
    sc.update(tr, now, mode, 6000);
    FrameCtx f{&tr, &sc, now, 33, 6000, linked, true, false, 72};
    th->draw(c, f);
  }
  float gx, gy, gr;
  gfx::gearPos(c, gx, gy, gr);
  gfx::gear(c, gx, gy, gr, th->palette().mid, th->palette().bg);
  savePPM(c, out);
}

int main(int argc, char** argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  int W = argc > 2 ? atoi(argv[2]) : 480, H = argc > 3 ? atoi(argv[3]) : 320;
  Canvas c;
  c.setColorDepth(16);
  c.createSprite(W, H);

  for (int i = 0; i < themeCount(); i++) {
    Theme* th = themeAt(i);
    for (int k = 0; k < th->colorCount(); k++) {
      th->setColor(k);
      run(c, th, ScanMode::Pulse, 6.3f, dir + "/" + th->name() + "_" + th->colorName(k) + "_pulse.ppm");
    }
    th->setColor(0);
    run(c, th, ScanMode::Sweep, 5.4f, dir + "/" + th->name() + "_sweep.ppm");
  }
  // settings menu, drawn in each style's palette
  Settings st;
  Menu menu;
  for (int i = 0; i < themeCount(); i++) {
    st.theme = i;
    Theme* th = themeAt(i);
    th->setColor(0);
    menu.open();
    menu.draw(c, st, *th, 1000);
    savePPM(c, dir + "/MENU_" + th->name() + ".ppm");
    // RADAR page, ghost row selected
    st.filter = 2; st.ghostN = 1;
    for (int k = 0; k < Menu::GHOSTS; k++) menu.nextRow();
    menu.draw(c, st, *th, 1000);
    savePPM(c, dir + "/MENU_RADAR_" + th->name() + ".ppm");
    menu.learnLeft = 3;
    menu.draw(c, st, *th, 1000);
    savePPM(c, dir + "/MENU_LEARN_" + th->name() + ".ppm");
    menu.learnLeft = -1; st.filter = 1; st.ghostN = 0;
  }
  printf("done\n");
}
