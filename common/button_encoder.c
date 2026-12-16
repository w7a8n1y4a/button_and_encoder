// SPDX-License-Identifier: AGPL-3.0-only
#include "button_encoder.h"

const char *const button_encoder_action_names[BUTTON_ENCODER_ACTION_COUNT] = {
    [BUTTON_ENCODER_ONE] = "One",
    [BUTTON_ENCODER_DOUBLE] = "Double",
    [BUTTON_ENCODER_LONG] = "Long",
    [BUTTON_ENCODER_RIGHT] = "Right",
    [BUTTON_ENCODER_LEFT] = "Left",
};

static void emit_long(button_encoder_gesture_t *gesture, button_encoder_emit_t emit, void *context)
{
    gesture->long_sent = true;
    gesture->waiting_for_click = false;
    emit(context, BUTTON_ENCODER_LONG);
}

void button_encoder_gesture_poll(button_encoder_gesture_t *gesture,
                                 const button_encoder_config_t *config,
                                 bool pressed, uint32_t changed_at, uint32_t now_ms,
                                 button_encoder_emit_t emit, void *context)
{
    const uint32_t edge_at = changed_at + config->debounce_ms;
    if (gesture->stable != pressed && now_ms - changed_at >= config->debounce_ms) {
        gesture->stable = pressed;
        if (pressed) {
            gesture->pressing = true;
            gesture->pressed_at = edge_at;
            gesture->long_sent = false;
        } else if (gesture->pressing) {
            gesture->pressing = false;
            if (!gesture->long_sent && edge_at - gesture->pressed_at >= config->long_press_ms) {
                emit_long(gesture, emit, context);
            } else if (!gesture->long_sent) {
                if (gesture->waiting_for_click &&
                    edge_at - gesture->released_at <= config->double_click_ms) {
                    gesture->waiting_for_click = false;
                    emit(context, BUTTON_ENCODER_DOUBLE);
                } else {
                    if (gesture->waiting_for_click) {
                        emit(context, BUTTON_ENCODER_ONE);
                    }
                    gesture->waiting_for_click = true;
                    gesture->released_at = edge_at;
                }
            }
        }
    }

    if (gesture->pressing && pressed && !gesture->long_sent &&
        now_ms - gesture->pressed_at >= config->long_press_ms) {
        emit_long(gesture, emit, context);
    }
    if (gesture->waiting_for_click && now_ms - gesture->released_at >= config->double_click_ms) {
        gesture->waiting_for_click = false;
        emit(context, BUTTON_ENCODER_ONE);
    }
}
