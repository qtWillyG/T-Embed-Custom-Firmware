#include "input.h"
#include "board.h"

#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"

// Most detented encoders produce 4 quadrature steps per click. If you get two
// menu moves per detent, set this to 2; if it skips, try 1.
#define ENC_STEPS_PER_DETENT 4
#define LONG_PRESS_US        (600 * 1000)
#define POLL_MS              2

// Quadrature state table indexed by (prev<<2 | cur). Valid single steps give
// +/-1, bounces/illegal transitions give 0. Flip CW/CCW by swapping ENC_A/ENC_B.
static const int8_t enc_lut[16] = {
    0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0
};

static QueueHandle_t s_queue;

QueueHandle_t input_queue(void) { return s_queue; }

static void post(input_event_t ev)
{
    xQueueSend(s_queue, &ev, 0);
}

static void input_task(void *arg)
{
    uint8_t prev_ab = (gpio_get_level(PIN_ENC_A) << 1) | gpio_get_level(PIN_ENC_B);
    int accum = 0;

    bool btn_up = true;          // true = released (line idles high)
    int64_t press_started = 0;

    for (;;) {
        // ---- encoder ----
        uint8_t ab = (gpio_get_level(PIN_ENC_A) << 1) | gpio_get_level(PIN_ENC_B);
        if (ab != prev_ab) {
            accum += enc_lut[((prev_ab << 2) | ab) & 0x0F];
            prev_ab = ab;
            if (accum >= ENC_STEPS_PER_DETENT) { accum = 0; post(INPUT_ROT_CW); }
            else if (accum <= -ENC_STEPS_PER_DETENT) { accum = 0; post(INPUT_ROT_CCW); }
        }

        // ---- button (active low) ----
        bool btn = gpio_get_level(PIN_ENC_BTN) != 0; // true = released
        if (btn_up && !btn) {
            press_started = esp_timer_get_time();     // pressed edge
        } else if (!btn_up && btn) {
            int64_t dur = esp_timer_get_time() - press_started; // released edge
            post(dur >= LONG_PRESS_US ? INPUT_LONG : INPUT_CLICK);
        }
        btn_up = btn;

        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void input_init(void)
{
    gpio_config_t in = {
        .pin_bit_mask = (1ULL << PIN_ENC_A) | (1ULL << PIN_ENC_B) | (1ULL << PIN_ENC_BTN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&in);

    s_queue = xQueueCreate(16, sizeof(input_event_t));
    xTaskCreate(input_task, "input", 3072, NULL, 5, NULL);
}
