# T-Embed FW

A from-scratch **ESP-IDF** multitool firmware for the **LilyGo T-Embed** (ESP32-S3),
in the spirit of Bruce / ESP32 Marauder. This first milestone gives you a clean,
extensible foundation plus a working **WiFi scanner**.

> ⚠️ **Intended use:** learning embedded/security development and testing **your own
> networks and devices**, plus authorized pentest/CTF work. Scanning passively for
> nearby access points is fine; don't use this (or anything you build on it) against
> networks or devices you don't own or have written permission to test.

## What's here

```
t-embed-fw/
├── CMakeLists.txt          # project
├── sdkconfig.defaults      # ESP32-S3 + 16MB flash + octal PSRAM
├── partitions.csv
└── main/
    ├── board.h / board.c   # T-Embed pin map + power-latch + backlight
    ├── display.h / .c      # ST7789 via esp_lcd + framebuffer + text/rect
    ├── font8x8.h           # public-domain 8x8 bitmap font
    ├── input.h / .c        # rotary encoder + button -> event queue
    ├── ui.h / .c           # menu engine + System Info screen
    ├── wifi_scan.h / .c     # the WiFi scanner module
    └── app_main.c          # boot + top-level menu
```

**Architecture:** each "module" is just a `void run(void)` that takes over the
screen and the input queue until the user long-presses to exit. Adding BLE scan,
IR, etc. later = write one `.c` with a `*_run()` and add a line to the menu in
`ui.c`. That's the same shape Bruce uses for its tool list.

## Controls

- **Rotate encoder** – move selection
- **Click** – select / (in scanner) rescan
- **Hold ~0.6 s** – back

## Build & flash

Requires **ESP-IDF v5.1+** (v5.3+ recommended — see the display note below).

```bash
cd t-embed-fw
idf.py set-target esp32s3      # run once
idf.py build
idf.py -p COMx flash monitor   # COMx = your T-Embed's serial port
```

(On Windows the port is like `COM5`; check Device Manager. If flashing fails,
hold BOOT while plugging in to force download mode.)

## Display bring-up (read this if the screen looks wrong)

I wrote the driver without being able to flash your unit, so the orientation/color
constants are best-guess defaults. They're all at the top of
[`main/display.c`](main/display.c). Fix by symptom:

| Symptom | Change |
|---|---|
| Totally black screen | Check `PIN_POWER_ON` is HIGH (it is, in `board_init`) and backlight on; try lowering `LCD_PCLK_HZ` to 20 MHz |
| Colors inverted (negative) | Flip `LCD_INVERT` |
| Red/blue swapped | Change `.rgb_ele_order` to `LCD_RGB_ELEMENT_ORDER_BGR` in `display.c` |
| Image upside-down / mirrored | Toggle `LCD_MIRROR_X` / `LCD_MIRROR_Y` |
| Portrait instead of landscape | Toggle `LCD_SWAP_XY` |
| A blank colored band on one edge / content shifted ~35px | Adjust `LCD_GAP_X` / `LCD_GAP_Y` (swap which one is 35) |
| Garbled pixels at high refresh | Lower `LCD_PCLK_HZ` |

**IDF version note:** on IDF **< 5.3**, the panel config field `.rgb_ele_order` is
called `.rgb_endian` and the enum is `LCD_RGB_ENDIAN_RGB`. One-line change in
`display_init()` if your toolchain complains.

## Encoder note

If the knob moves the menu the wrong direction, swap `PIN_ENC_A`/`PIN_ENC_B` in
`board.h`. If it moves two steps per detent (or skips), change
`ENC_STEPS_PER_DETENT` in `input.c` (try 2 or 1).

## Verified facts

Pin map is from LilyGo's official `examples/factory/pin_config.h`. The big one:
**GPIO46 must be driven HIGH at boot** (power latch) — handled first in `board_init()`.

## Roadmap ideas (next modules)

- BLE scanner (`esp_nimble` / `esp_gap_ble`)
- WiFi packet sniffer (promiscuous mode → channel hop → packet stats)
- IR transmit/receive (RMT peripheral) — needs an external IR LED/receiver
- SD card browser (the SD pins are already in `board.h`)
- APA102 RGB LED effects (pins in `board.h`)
- Battery gauge via `PIN_BAT_ADC` (GPIO4, ADC1)
```
