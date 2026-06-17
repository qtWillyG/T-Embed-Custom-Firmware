// display.h - ST7789 framebuffer + tiny text/graphics API for the T-Embed.
//
// The panel is 170x320 native; we drive it in landscape as 320x170.
// You draw into an in-RAM framebuffer with the helpers below, then call
// display_flush() to push the whole frame to the screen over SPI.
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define LCD_W 320
#define LCD_H 170

// RGB565, byte-swapped so the bytes land big-endian on the SPI wire (which is
// what the ST7789 expects). Build all colors through COLOR().
#define RGB565_RAW(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define SWAP16(x)           ((uint16_t)((((x) >> 8) & 0x00FF) | (((x) << 8) & 0xFF00)))
#define COLOR(r, g, b)      (SWAP16(RGB565_RAW((r), (g), (b))))

#define COL_BLACK   COLOR(0, 0, 0)
#define COL_WHITE   COLOR(255, 255, 255)
#define COL_RED     COLOR(255, 0, 0)
#define COL_GREEN   COLOR(0, 220, 0)
#define COL_BLUE    COLOR(40, 120, 255)
#define COL_YELLOW  COLOR(255, 220, 0)
#define COL_CYAN    COLOR(0, 220, 220)
#define COL_MAGENTA COLOR(255, 0, 255)
#define COL_GRAY    COLOR(150, 150, 150)
#define COL_DKGRAY  COLOR(35, 35, 40)
#define COL_ORANGE  COLOR(255, 140, 0)

esp_err_t display_init(void);

void display_clear(uint16_t color);
void display_fill_rect(int x, int y, int w, int h, uint16_t color);

// Draw one glyph / a string at the given top-left pixel. `scale` >= 1 enlarges
// the 8x8 cell. Background is drawn opaque.
void display_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale);
void display_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale);

// Push the framebuffer to the panel. Blocks until the previous flush finished.
void display_flush(void);
