#include "theme.h"

Theme* makeTrackerTheme();
Theme* makeTargetingTheme();
Theme* makeSpectralTheme();

int themeCount() { return 3; }

Theme* themeAt(int i) {
  switch (i % 3) {
    case 1:  return makeTargetingTheme();
    case 2:  return makeSpectralTheme();
    default: return makeTrackerTheme();
  }
}
