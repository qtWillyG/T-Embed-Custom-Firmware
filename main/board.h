// board.h - LilyGo T-Embed (ESP32-S3) pin map.
//
// Pin numbers verified against LilyGo's official examples/factory/pin_config.h.
// These are identical for the plain T-Embed and the T-Embed CC1101 (the CC1101
// variant just adds the radio/NFC pins at the bottom).
#pragma once

#include <stdbool.h>
#include "driver/spi_master.h"

// ---- Power ----------------------------------------------------------------
// CRITICAL: this is a power-latch enable. It MUST be driven HIGH early in boot
// or the board's regulators cut out and nothing (including the LCD) powers up.
#define PIN_POWER_ON     46

// ---- ST7789 LCD (SPI) -----------------------------------------------------
#define PIN_LCD_MOSI     11
#define PIN_LCD_CLK      12
#define PIN_LCD_CS       10
#define PIN_LCD_DC       13
#define PIN_LCD_RST      9
#define PIN_LCD_BL       15      // backlight, active high
#define LCD_SPI_HOST     SPI2_HOST

// ---- Rotary encoder + push button ----------------------------------------
#define PIN_ENC_A        2
#define PIN_ENC_B        1
#define PIN_ENC_BTN      0       // also the BOOT strapping pin; fine to read at runtime

// ---- Battery / misc (not used yet, here for reference) --------------------
#define PIN_BAT_ADC      4
#define PIN_I2C_SDA      18
#define PIN_I2C_SCL      8
#define PIN_APA102_DATA  42
#define PIN_APA102_CLK   45
#define PIN_SD_CS        39
#define PIN_SD_SCK       40
#define PIN_SD_MOSI      41
#define PIN_SD_MISO      38

// Brings up the power latch and backlight GPIO. Call this first in app_main().
void board_init(void);

// Backlight on/off (simple GPIO; swap for LEDC PWM later if you want dimming).
void board_backlight(bool on);
