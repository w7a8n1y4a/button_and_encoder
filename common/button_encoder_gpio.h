// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "button_encoder.h"
#include "esp_err.h"

void button_encoder_resolve_pins(button_encoder_config_t *config);
bool button_encoder_gpio_valid(int gpio);

/* Configure and poll from the same task. Poll callbacks should return promptly. */
esp_err_t button_encoder_configure(const button_encoder_config_t *config);
bool button_encoder_is_ready(void);
void button_encoder_poll(button_encoder_emit_t emit, void *context);
