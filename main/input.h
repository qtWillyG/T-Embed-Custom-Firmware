// input.h - rotary encoder + push button, surfaced as a FreeRTOS event queue.
#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef enum {
    INPUT_ROT_CW = 1,   // rotate clockwise  -> "down"/next
    INPUT_ROT_CCW,      // rotate counter-cw -> "up"/prev
    INPUT_CLICK,        // short press of the encoder button
    INPUT_LONG,         // long press (~600 ms) -> typically "back"
} input_event_t;

// Starts the polling task. Call once after board_init().
void input_init(void);

// Queue of input_event_t. Block on it with xQueueReceive().
QueueHandle_t input_queue(void);
