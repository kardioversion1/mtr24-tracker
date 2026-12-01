# MTR-24 Motion Tracker

[![build](https://github.com/kardioversion1/mtr24-tracker/actions/workflows/build.yml/badge.svg)](https://github.com/kardioversion1/mtr24-tracker/actions/workflows/build.yml)

Handheld motion tracker built from an **HLK-LD2450 24 GHz radar** and a **4.0 in ESP32-S3 touch display** (LCDWIKI / Hosyond ES3C40P). It tracks up to three people in a 120 degree sector up to 6 m ahead and plots them live with sound and lights.

The 3D-printed case is on MakerWorld: **[ADD MAKERWORLD LINK]**

**Full build plan (PDF):** [docs/build/MTR-24_Build_Plan.pdf](docs/build/MTR-24_Build_Plan.pdf): parts, printing, wiring diagram, assembly, flashing and setup.
**Ready-to-flash firmware:** `firmware/` or the [Releases](https://github.com/kardioversion1/mtr24-tracker/releases) page.

![Styles and settings](docs/mtr24_screens.png)

## Features

- **Styles:** three display styles, each with its own colours and sounds:
  - **TRACKER:** phosphor fan display with pulse or sweep scan. Military sound: metallic sonar ping, rising return chirps, klaxon alerts
  - **TARGETING:** vector HUD with a perspective grid and lock-on brackets. Space-fighter sound: computer bleeps and chatter, laser-style zaps, power-up whine
  - **SPECTRAL:** field-strength meter, reactive oscilloscope trace and detector clicks. Ghost-detector sound: theremin warbles, Geiger ticks, and a spooky startup jingle
- **Settings menu:** tap the gear in the bottom-left corner. Two pages, saved to flash:
  - **DISPLAY:** style, colour, pulse/sweep, volume, sound on/off, brightness
  - **RADAR:** range (3 / 4.5 / 6 m), ghost filter, single/multi target, learned ghost spots, left/right mirror
- **Ghost filtering:** hides the false targets that 24 GHz radars report from reflections (see "Ghost targets" below).
- **Sound:** all generated in code (no sound files). The ping rate rises as targets close in.
- **RGB LED:** the on-board LED flashes in the style colour on each target hit.
- **Demo mode:** simulated targets, for testing without the radar.

Sound samples of each style are in `docs/sounds/` (`style_*.wav` = someone walking up; `style_*_alerts.wav` = startup and alerts).

## Parts

| Part | Notes |
|---|---|
| LCDWIKI / Hosyond ES3C40P | 4.0 in ESP32-S3 IPS touch display (ST7796S 480 x 320, FT6336U touch, ES8311 audio), N16R8 |
| HLK-LD2450 | 24 GHz mmWave radar, 3-target tracking |
| 2 x 18650 Li-ion | in parallel, same model and charge level |
| TP4056 USB-C module | the 6-pad version with protection (DW01A + 8205A chips) |
| XL6009 DC-DC boost | set to **5.0 V** before connecting the radar |
| 12 mm latching push switch | for power |
| USB-C panel jack (2-wire) | charge port |
| Speaker | 40 x 28 mm, 8 ohm, 1-2 W, 1.25 mm 2-pin plug |
| 20 x M3 heat-set inserts | plus M3 screws: 8 x M3x12, 8 x M3x8, 4 x M3x6 |

## Wiring

```
USB-C jack ──► TP4056  + / −   (input pads beside the module's own USB port)
TP4056 B+ / B− ──► 18650 x2 in parallel
TP4056 OUT+ ──► power switch ──┬──► display battery socket (+)
                               └──► XL6009 IN+
TP4056 OUT− ───────────────────┬──► display battery socket (−)
                               └──► XL6009 IN−
XL6009 OUT+ / OUT− (5.0 V) ──► LD2450 5V / GND
LD2450 TX ──► display UART connector RX0 (GPIO44)
LD2450 RX ──► display UART connector TX0 (GPIO43)
Speaker ──► display speaker socket
```

- **Common ground:** every ground is shared through the battery negative. The radar's GND must connect to that ground.
- **Charging:** the switch sits after the charger, so the cells charge even when the tracker is off. Charge with the tracker switched off.
- **Radar mounting:** the radar mounts upright, with its long side horizontal, facing out through the front window.

## Flashing

### Option A: browser, nothing to install (Chrome or Edge, not Safari)

1. Download a `.bin` from `firmware/` (or the Releases page):
   - `mtr24_v0.4.1_es3c40p_demo_merged.bin`: simulated targets. **Flash this first.**
   - `mtr24_v0.4.1_es3c40p_merged.bin`: the real radar firmware.
2. Open https://espressif.github.io/esptool-js/ and connect at 921600 baud.
3. Set flash address **0x0**, choose the file, and click Program. Then press RESET.
4. If it won't connect: hold BOOT, tap RESET, release BOOT, and try again.

### Option B: Arduino IDE 2.x

1. **Board support:** Boards Manager → install **esp32 by Espressif Systems** (3.x).
2. **Library:** Library Manager → install **LovyanGFX** by lovyan03.
3. **Open the sketch:** open `arduino/MTR24/MTR24.ino` from an extracted copy. Keep the whole MTR24 folder together.
4. **Tools menu:**
   - Board: **ESP32S3 Dev Module**
   - USB CDC On Boot: **Enabled**
   - Flash Size: **16MB**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
   - PSRAM: **OPI PSRAM**
5. **Demo first:** set `DEMO_MODE 1` in `config.h`. Upload. Set it back to 0 once the radar is wired.

### Option C: PlatformIO

```
pio run -e es3c40p_demo -t upload     # demo
pio run -e es3c40p -t upload          # real radar
pio device monitor                    # serial log at 115200
```

## Using it

- **Gear (bottom-left) or a short press on BOOT:** opens Settings. Tap DONE to save.
- **Hold BOOT 0.6-2 s:** next style.
- **Hold BOOT over 2 s:** mute.
- **In the menu without touch:**
  - Short press: next row
  - Hold: change the value
  - Hold over 2 s: close the menu

## Range

The LD2450 is rated to **6 m** straight ahead, and **3 m** to either side (the side limit is fixed in the radar). The widest corners of the 120 degree fan beyond about 3.5 m never show targets. Detection of a still or slow person is weaker than a walking one, and drops off past roughly 4-5 m. The RANGE setting only zooms the display.

## Ghost targets

24 GHz radar sees reflections off walls, furniture, metal, and your own arms or the case, and reports some of them as people. They usually sit still in one spot. Settings → RADAR has three tools, from least to most aggressive:

1. **GHOST FILTER** (OFF / LOW / MED / HIGH, default LOW). A target must persist for 0.3 / 0.5 / 0.8 s before it is drawn, and a target that has **never moved** since it appeared is hidden after 20 / 8 / 3 s. Anything that moves is always drawn, and a person who walks in and then stands still stays on screen.
2. **GHOST SPOTS → LEARN.** Aim at an empty area, keep yourself behind the device, and tap LEARN. For 5 s it records where false targets appear (up to 4 spots, saved to flash). Still targets inside those spots are hidden immediately. A target that moves through a spot is still shown. Spots are relative to the device, so this suits a ghost that follows the tracker wherever you point it (a reflection off the case or your hands). CLEAR removes them.
3. **TARGETS → SINGLE.** The radar reports only its strongest return. This removes most multipath ghosts but tracks only one person.

The serial log prints `filtered N` every 5 s, which is how many detections the filter is currently hiding.

## Releasing a new version (maintainers)

GitHub Actions builds all three boards on every push. To publish flashable files, tag the commit:

```
git tag v0.4.2 && git push origin v0.4.2
```

The workflow creates a release with merged `.bin` files for each board attached. See `CHANGELOG.md` for history.

## Troubleshooting

| Symptom | Fix |
|---|---|
| "RADAR LINK LOST" flashing | Check TX/RX are crossed (radar TX → GPIO44), the radar has 5 V, and the solder joints are good |
| Targets move the wrong way left/right | Settings → RADAR → MIRROR L/R |
| A fake person sits in the same place | See "Ghost targets" above |
| Taps land in the wrong place | Serial Monitor prints `touch: raw ... -> screen ...` on each tap. Adjust `TOUCH_SWAP_XY` / `TOUCH_INVERT_X` / `TOUCH_INVERT_Y` in `config.h` |
| Image upside down | `LCD_ROTATION` 1 → 3 in `config.h` (the touch flags then need flipping too) |
| Colours look like a negative | `LCD_INVERT false` |
| Garbled picture | `LCD_SPI_HZ 40000000` |
| Battery % wrong | Check `BATT_DIVIDER` against a multimeter |

## Repository layout

| Path | Contents |
|---|---|
| `src/`, `include/`, `platformio.ini` | PlatformIO project (the main source) |
| `arduino/MTR24/` | the same code laid out as an Arduino IDE sketch |
| `firmware/` | ready-to-flash merged `.bin` files |
| `tools/` | PC tools: screenshot renderer for every style (real firmware drawing code) and WAV renderers for the sounds |
| `docs/` | screenshots and sound samples |

## License

- **Firmware:** MIT (see `LICENSE`).
- **LovyanGFX** (by lovyan03): FreeBSD license. It isn't included here, so install it from the Arduino Library Manager or let PlatformIO fetch it.
- **Display styles and sounds:** original designs.
