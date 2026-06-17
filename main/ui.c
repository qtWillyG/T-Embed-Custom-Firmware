#include "ui.h"
#include "display.h"
#include "input.h"
#include "wifi_scan.h"

#include <stdio.h>
#include <string.h>
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_mac.h"
#include "esp_idf_version.h"

#define HEADER_H   20
#define ROW_H      18
#define LIST_TOP   (HEADER_H + 2)
#define LIST_ROWS  ((LCD_H - LIST_TOP) / ROW_H)

static void draw_header(const char *title)
{
    display_fill_rect(0, 0, LCD_W, HEADER_H, COL_BLUE);
    display_text(6, 6, title, COL_WHITE, COL_BLUE, 1);
}

static void draw_menu(const char *title, const menu_item_t *items, int count, int sel)
{
    display_clear(COL_BLACK);
    draw_header(title);

    int top = 0;
    if (sel >= LIST_ROWS) top = sel - LIST_ROWS + 1;

    for (int row = 0; row < LIST_ROWS && (top + row) < count; row++) {
        int idx = top + row;
        int y = LIST_TOP + row * ROW_H;
        uint16_t fg = COL_WHITE, bg = COL_BLACK;
        if (idx == sel) {
            bg = COL_ORANGE;
            fg = COL_BLACK;
            display_fill_rect(0, y, LCD_W, ROW_H, bg);
        }
        display_text(10, y + 5, items[idx].name, fg, bg, 1);
    }
    display_flush();
}

void ui_menu(const char *title, const menu_item_t *items, int count)
{
    int sel = 0;
    QueueHandle_t q = input_queue();
    draw_menu(title, items, count, sel);

    input_event_t ev;
    while (xQueueReceive(q, &ev, portMAX_DELAY)) {
        switch (ev) {
        case INPUT_ROT_CW:  if (sel < count - 1) sel++; break;
        case INPUT_ROT_CCW: if (sel > 0) sel--; break;
        case INPUT_CLICK:
            if (items[sel].run) items[sel].run();
            break;
        case INPUT_LONG:
            return; // back out of this menu
        }
        draw_menu(title, items, count, sel);
    }
}

// --- a small built-in "System Info" module --------------------------------
static void sysinfo_run(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    char line[48];
    display_clear(COL_BLACK);
    draw_header("System Info");

    int y = LIST_TOP;
    snprintf(line, sizeof(line), "Chip: ESP32-S3 r%d", chip.revision);
    display_text(6, y, line, COL_WHITE, COL_BLACK, 1); y += 16;
    snprintf(line, sizeof(line), "Cores: %d", chip.cores);
    display_text(6, y, line, COL_WHITE, COL_BLACK, 1); y += 16;
    snprintf(line, sizeof(line), "MAC: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    display_text(6, y, line, COL_GRAY, COL_BLACK, 1); y += 16;
    snprintf(line, sizeof(line), "Heap free: %u KB",
             (unsigned)(esp_get_free_heap_size() / 1024));
    display_text(6, y, line, COL_GREEN, COL_BLACK, 1); y += 16;
    snprintf(line, sizeof(line), "PSRAM free: %u KB",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    display_text(6, y, line, COL_GREEN, COL_BLACK, 1); y += 16;
    snprintf(line, sizeof(line), "IDF %s", esp_get_idf_version());
    display_text(6, y, line, COL_GRAY, COL_BLACK, 1); y += 16;

    display_text(6, LCD_H - 12, "Click/Hold = back", COL_GRAY, COL_BLACK, 1);
    display_flush();

    // Wait for a long-press to leave.
    QueueHandle_t q = input_queue();
    input_event_t ev;
    while (xQueueReceive(q, &ev, portMAX_DELAY)) {
        if (ev == INPUT_LONG || ev == INPUT_CLICK) return;
    }
}

void ui_main_menu(void)
{
    static const menu_item_t items[] = {
        { "WiFi Scanner", wifi_scan_run },
        { "System Info",  sysinfo_run },
    };
    const int count = sizeof(items) / sizeof(items[0]);

    for (;;) {
        ui_menu("T-Embed FW", items, count);
        // Long-press at the top level just redraws the menu (nowhere to go back to).
    }
}
