#!/bin/sh
# Build the PC screenshot tool against LovyanGFX's Linux framebuffer backend.
# Usage: tools/build_preview.sh /path/to/LovyanGFX/src
set -e
L="$1"
cd "$(dirname "$0")/.."
SRCS=$(find "$L/lgfx" -name '*.cpp' -not -path '*/platforms/*' ; find "$L/lgfx/v1/platforms/framebuffer" -name '*.cpp' 2>/dev/null)
CSRCS=$(find "$L/lgfx" -name '*.c' -not -path '*/platforms/*')
mkdir -p /tmp/lgfx_cobj
for f in $CSRCS; do gcc -O1 -w -I"$L" -c "$f" -o "/tmp/lgfx_cobj/$(basename "$f").o"; done
g++ -std=gnu++17 -O1 -DLGFX_LINUX_FB -DLGFX_USE_V1 -I"$L" -Isrc -Iinclude -w \
    tools/preview_themes.cpp src/theme_tracker.cpp src/theme_targeting.cpp src/theme_spectral.cpp \
    src/themes.cpp src/menu.cpp src/scan.cpp src/tracker.cpp src/ld2450.cpp $SRCS /tmp/lgfx_cobj/*.o \
    -o /tmp/preview_themes -lpthread
echo built /tmp/preview_themes
