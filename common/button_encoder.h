// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUTTON_ENCODER_ONE,
    BUTTON_ENCODER_DOUBLE,
    BUTTON_ENCODER_LONG,
    BUTTON_ENCODER_RIGHT,
    BUTTON_ENCODER_LEFT,
    BUTTON_ENCODER_ACTION_COUNT,
} button_encoder_action_t;

typedef void (*button_encoder_emit_t)(void *context, button_encoder_action_t action);

extern const char *const button_encoder_action_names[BUTTON_ENCODER_ACTION_COUNT];

typedef struct {
    int button_gpio;
    int clk_gpio;
    int dt_gpio;
    bool encoder_enabled;
    uint16_t debounce_ms;
    uint16_t double_click_ms;
    uint16_t long_press_ms;
} button_encoder_config_t;

typedef struct {
    uint16_t right;
    uint8_t count;
} button_encoder_turns_t;

typedef struct {
    button_encoder_turns_t turns;
    int8_t steps;
    uint8_t phase;
} button_encoder_rotation_t;

/* Four valid quadrature edges form one detent. The GPIO ISR calls this under its lock. */
static inline __attribute__((always_inline))
void button_encoder_rotation_edge(volatile button_encoder_rotation_t *rotation, bool clk, bool dt)
{
    const uint8_t next = (uint8_t)((clk << 1) | dt);
    const uint8_t previous = rotation->phase;
    const uint8_t changed = next ^ previous;
    rotation->phase = next;
    if (changed == 3) {
        rotation->steps = 0;
        return;
    }
    if (changed == 0) {
        return;
    }
    const bool equal = previous == 0 || previous == 3;
    const int steps = rotation->steps + ((changed == 2) == equal ? 1 : -1);
    if (steps != 4 && steps != -4) {
        rotation->steps = (int8_t)steps;
        return;
    }
    rotation->steps = 0;
    if (rotation->turns.count < 16) {
        rotation->turns.right |= (uint16_t)((steps > 0) << rotation->turns.count);
        ++rotation->turns.count;
    }
}

typedef struct {
    uint32_t pressed_at;
    uint32_t released_at;
    bool stable;
    bool pressing;
    bool long_sent;
    bool waiting_for_click;
} button_encoder_gesture_t;

void button_encoder_gesture_poll(button_encoder_gesture_t *gesture,
                                 const button_encoder_config_t *config,
                                 bool pressed, uint32_t changed_at, uint32_t now_ms,
                                 button_encoder_emit_t emit, void *context);
