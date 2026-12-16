// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PU8266_LOG_DEBUG,
    PU8266_LOG_INFO,
    PU8266_LOG_WARNING,
    PU8266_LOG_ERROR,
    PU8266_LOG_CRITICAL,
} pu8266_log_level_t;

void pu8266_log_configure(const char *minimum, int64_t history_limit);

/* Component names must be static strings. Producers never write to UART or MQTT. */
void pu8266_log(pu8266_log_level_t level, const char *component, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

/* Called only by the network task. */
void pu8266_log_console(void);
bool pu8266_log_publish(bool replay, int (*publish)(const char *), unsigned *sent);
