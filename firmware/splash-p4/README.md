# BinBright splash test (ESP32-P4 4.3-inch board)

Shows the BinBright logo, centred and fading in, on the composter's
800x480 screen, with one short line under it ("Composter starting up").
Nothing else runs.

This is the P4 version of `..\binbright-splash` (which targets the
ESP32-S3 version of the Waveshare 4.3-inch board). The composter's
screen is the **Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3** (480x800
MIPI-DSI glass, shown on its side as 800x480). The screen setup is the
one `bedside-display-p4` uses on the same board. Not part of Medication
Diary; don't commit it there.

First flashed 2026-12-08 to a new board on COM7 (CH343, chip rev v3.2).
Log: `board: Panel up: 800x480`, `binbright: Splash up: logo 400x256`,
no reboots.

## Build and flash (ESP-IDF 5.5.6, LVGL 9.5)

```
cd <this folder>
powershell -NoProfile -ExecutionPolicy Bypass -File C:\esp\v5.5.6\idf55.ps1 set-target esp32p4   (first time only)
powershell -NoProfile -ExecutionPolicy Bypass -File C:\esp\v5.5.6\idf55.ps1 -p COM7 flash monitor
```

The build is for chip revision 3.x (`CONFIG_ESP32P4_REV_MIN_300`), the
same as the bedside boards.

## Swapping in a better logo

```
pip install pillow numpy
python tools/make_logo.py path\to\new_logo.png
```

then flash again. `--width`, `--max-height` and `--transparent` work as
in the S3 version. The script writes LVGL 9 images (RGB565, or RGB565A8
with `--transparent`), so its output is not interchangeable with the
S3 folder's `logo_img.c`.

## Files

- `main/main.c`: panel start and the splash screen (background, logo, text line, fade)
- `main/logo_img.c`: the logo as RGB565 pixels (generated, don't edit)
- `tools/make_logo.py`: logo file to `logo_img.c` + `preview/splash_preview.png`
- `source/`: the logo files used so far
