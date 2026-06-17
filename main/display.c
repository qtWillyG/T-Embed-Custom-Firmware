#include "display.h"
#include "board.h"
#include "font8x8.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"

static const char *TAG = "display";

// ---------------------------------------------------------------------------
// Orientation / color bring-up knobs.
//
// I can't flash your board from here, so these are the most commonly-correct
// values for the T-Embed. If the image looks wrong, see the README "Display
// bring-up" section -- it maps each symptom to exactly which line to change.
#define LCD_SWAP_XY     true     // landscape
#define LCD_MIRROR_X    true
#define LCD_MIRROR_Y    false
#define LCD_INVERT      true     // ST7789 panels almost always need this on
#define LCD_GAP_X       0
#define LCD_GAP_Y       35       // (240-170)/2 centering offset, on Y after swap
#define LCD_PCLK_HZ     (40 * 1000 * 1000)   // bump to 80 MHz once it works
// ---------------------------------------------------------------------------

static esp_lcd_panel_handle_t s_panel;
static uint16_t *s_fb;                 // LCD_W * LCD_H, RGB565 (byte-swapped)
static SemaphoreHandle_t s_flush_done; // given by the SPI "transfer done" ISR

static bool IRAM_ATTR on_trans_done(esp_lcd_panel_io_handle_t io,
                                    esp_lcd_panel_io_event_data_t *e,
                                    void *ctx)
{
    BaseType_t hp = pdFALSE;
    xSemaphoreGiveFromISR(s_flush_done, &hp);
    return hp == pdTRUE;
}

esp_err_t display_init(void)
{
    s_fb = heap_caps_malloc(LCD_W * LCD_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    if (!s_fb) {
        // Fall back to internal RAM if PSRAM isn't enabled/available.
        s_fb = heap_caps_malloc(LCD_W * LCD_H * sizeof(uint16_t), MALLOC_CAP_DMA);
    }
    if (!s_fb) {
        ESP_LOGE(TAG, "framebuffer alloc failed");
        return ESP_ERR_NO_MEM;
    }

    s_flush_done = xSemaphoreCreateBinary();
    xSemaphoreGive(s_flush_done); // first flush should not wait

    const spi_bus_config_t buscfg = {
        .mosi_io_num = PIN_LCD_MOSI,
        .sclk_io_num = PIN_LCD_CLK,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_W * LCD_H * sizeof(uint16_t) + 64,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    const esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = LCD_PCLK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
        .on_color_trans_done = on_trans_done,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST,
                                             &io_cfg, &io));

    const esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        // NOTE: on IDF < 5.3 this field is named `.rgb_endian` and the enum is
        // LCD_RGB_ENDIAN_RGB. On 5.3+ it's `.rgb_ele_order` as below.
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &s_panel));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, LCD_INVERT));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(s_panel, LCD_SWAP_XY));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, LCD_MIRROR_X, LCD_MIRROR_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(s_panel, LCD_GAP_X, LCD_GAP_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    display_clear(COL_BLACK);
    display_flush();
    board_backlight(true);

    ESP_LOGI(TAG, "ST7789 %dx%d ready", LCD_W, LCD_H);
    return ESP_OK;
}

void display_clear(uint16_t color)
{
    // memset works because both bytes of the 565 value are written; for a
    // generic color we fill word by word.
    if ((color & 0xFF) == (color >> 8)) {
        memset(s_fb, color & 0xFF, LCD_W * LCD_H * sizeof(uint16_t));
    } else {
        for (int i = 0; i < LCD_W * LCD_H; i++) s_fb[i] = color;
    }
}

void display_fill_rect(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;

    for (int row = y; row < y + h; row++) {
        uint16_t *p = &s_fb[row * LCD_W + x];
        for (int col = 0; col < w; col++) p[col] = color;
    }
}

void display_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale)
{
    if (scale < 1) scale = 1;
    if ((uint8_t)c < FONT_FIRST || (uint8_t)c > FONT_LAST) c = '?';
    const uint8_t *glyph = font8x8[(uint8_t)c - FONT_FIRST];

    for (int row = 0; row < FONT_H; row++) {
        uint8_t bits = glyph[row];
        for (int col = 0; col < FONT_W; col++) {
            uint16_t px = (bits & (1 << col)) ? fg : bg;
            display_fill_rect(x + col * scale, y + row * scale, scale, scale, px);
        }
    }
}

void display_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale)
{
    if (scale < 1) scale = 1;
    int cx = x;
    for (; *s; s++) {
        if (*s == '\n') { cx = x; y += (FONT_H + 1) * scale; continue; }
        display_char(cx, y, *s, fg, bg, scale);
        cx += FONT_W * scale;
    }
}

void display_flush(void)
{
    // Wait for any in-flight transfer to finish before reusing the buffer.
    xSemaphoreTake(s_flush_done, portMAX_DELAY);
    esp_lcd_panel_draw_bitmap(s_panel, 0, 0, LCD_W, LCD_H, s_fb);
}
