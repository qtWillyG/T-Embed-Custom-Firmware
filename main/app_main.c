#include "board.h"
#include "display.h"
#include "input.h"
#include "ui.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "main";

void app_main(void)
{
    board_init();                 // power latch HIGH first, or the board dies
    ESP_ERROR_CHECK(display_init());
    input_init();

    // Splash
    display_clear(COL_BLACK);
    display_text(10, 30, "T-Embed FW", COL_CYAN, COL_BLACK, 3);
    display_text(10, 70, "esp-idf multitool", COL_GRAY, COL_BLACK, 1);
    display_text(10, 120, "turn knob to navigate", COL_GRAY, COL_BLACK, 1);
    display_flush();
    ESP_LOGI(TAG, "booted");
    vTaskDelay(pdMS_TO_TICKS(1200));

    ui_main_menu();               // never returns
}
