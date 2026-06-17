#include "wifi_scan.h"
#include "display.h"
#include "input.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "nvs_flash.h"

static const char *TAG = "wifi_scan";

#define SCAN_MAX   40
#define HEADER_H   20
#define ROW_H      14
#define LIST_TOP   (HEADER_H + 2)
#define FOOTER_H   12
#define LIST_ROWS  ((LCD_H - LIST_TOP - FOOTER_H) / ROW_H)

static wifi_ap_record_t s_recs[SCAN_MAX];

// One-time WiFi stack bring-up (STA mode, not connected to anything).
static void wifi_ensure_init(void)
{
    static bool done = false;
    if (done) return;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    done = true;
}

static int cmp_rssi(const void *a, const void *b)
{
    return ((const wifi_ap_record_t *)b)->rssi - ((const wifi_ap_record_t *)a)->rssi;
}

static const char *auth_str(wifi_auth_mode_t m)
{
    switch (m) {
    case WIFI_AUTH_OPEN:            return "OPEN";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/2";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/3";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-E";
    default:                        return "?";
    }
}

// Color-code signal strength.
static uint16_t rssi_color(int8_t rssi)
{
    if (rssi >= -60) return COL_GREEN;
    if (rssi >= -75) return COL_YELLOW;
    return COL_RED;
}

// Blocking scan across all channels. Returns number of APs found.
static int do_scan(void)
{
    wifi_scan_config_t sc = { .show_hidden = true };
    esp_err_t err = esp_wifi_scan_start(&sc, true /* block */);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "scan_start: %s", esp_err_to_name(err));
        return 0;
    }
    uint16_t num = SCAN_MAX;
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&num, s_recs));
    qsort(s_recs, num, sizeof(s_recs[0]), cmp_rssi);
    ESP_LOGI(TAG, "found %u APs", num);
    return num;
}

static void draw_status(const char *msg)
{
    display_clear(COL_BLACK);
    display_fill_rect(0, 0, LCD_W, HEADER_H, COL_BLUE);
    display_text(6, 6, "WiFi Scanner", COL_WHITE, COL_BLUE, 1);
    display_text(6, LCD_H / 2 - 4, msg, COL_CYAN, COL_BLACK, 1);
    display_flush();
}

static void draw_list(int count, int sel)
{
    int top = 0;
    if (sel >= LIST_ROWS) top = sel - LIST_ROWS + 1;

    display_clear(COL_BLACK);
    display_fill_rect(0, 0, LCD_W, HEADER_H, COL_BLUE);

    char hdr[40];
    snprintf(hdr, sizeof(hdr), "WiFi Scanner  (%d)", count);
    display_text(6, 6, hdr, COL_WHITE, COL_BLUE, 1);

    char line[64];
    for (int row = 0; row < LIST_ROWS && (top + row) < count; row++) {
        int idx = top + row;
        int y = LIST_TOP + row * ROW_H;
        wifi_ap_record_t *r = &s_recs[idx];

        uint16_t bg = (idx == sel) ? COL_DKGRAY : COL_BLACK;
        if (idx == sel) display_fill_rect(0, y, LCD_W, ROW_H, bg);

        // "-54 c06 WPA2 SomeSSID"
        char ssid[24];
        snprintf(ssid, sizeof(ssid), "%s",
                 r->ssid[0] ? (char *)r->ssid : "<hidden>");
        snprintf(line, sizeof(line), "%4d c%02u %-6s %s",
                 r->rssi, r->primary, auth_str(r->authmode), ssid);
        display_text(4, y + 3, line, rssi_color(r->rssi), bg, 1);
    }

    display_text(4, LCD_H - 10, "Click:rescan  Hold:back", COL_GRAY, COL_BLACK, 1);
    display_flush();
}

void wifi_scan_run(void)
{
    wifi_ensure_init();

    QueueHandle_t q = input_queue();
    int sel = 0, count = 0;
    bool need_scan = true;

    for (;;) {
        if (need_scan) {
            draw_status("Scanning...");
            count = do_scan();
            sel = 0;
            need_scan = false;
        }
        draw_list(count, sel);

        input_event_t ev;
        if (xQueueReceive(q, &ev, portMAX_DELAY)) {
            switch (ev) {
            case INPUT_ROT_CW:  if (sel < count - 1) sel++; break;
            case INPUT_ROT_CCW: if (sel > 0) sel--; break;
            case INPUT_CLICK:   need_scan = true; break;
            case INPUT_LONG:    return; // back to main menu (wifi stays initialized)
            }
        }
    }
}
