#include "board.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void board_backlight(bool on)
{
    gpio_set_level(PIN_LCD_BL, on ? 1 : 0);
}

void board_init(void)
{
    // 1) Latch power ON before anything else.
    gpio_config_t pwr = {
        .pin_bit_mask = (1ULL << PIN_POWER_ON) | (1ULL << PIN_LCD_BL),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&pwr);

    gpio_set_level(PIN_POWER_ON, 1);
    gpio_set_level(PIN_LCD_BL, 0);   // keep backlight off until the panel is ready

    // Give the rails a moment to settle.
    vTaskDelay(pdMS_TO_TICKS(50));
}
