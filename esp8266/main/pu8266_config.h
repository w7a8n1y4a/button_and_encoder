#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "button_encoder_gpio.h"
#include "cJSON.h"
#include "esp_err.h"

#define PU8266_ENV_LIMIT 8192

typedef struct {
    char *strings;
    const char *ssid;
    const char *password;
    const char *token;
    const char *tag;
    const char *broker;
    char origin[160];
    char uuid[37];
    char log_minimum[sizeof("Critical")];
    int64_t log_limit;
    int broker_port;
    int keepalive;
    int state_interval;
    button_encoder_config_t controls;
    const char *action_messages[BUTTON_ENCODER_ACTION_COUNT];
} pu8266_config_t;

static inline bool pu8266_mqtt_tls(const pu8266_config_t *config)
{
    return config->broker_port == 8883;
}

bool pu8266_config_parse(const char *text, size_t length, pu8266_config_t *result);
void pu8266_config_free(pu8266_config_t *config);
esp_err_t pu8266_config_load(pu8266_config_t *config);
esp_err_t pu8266_config_save(const char *text, size_t length);
/* blob reserves sizeof(uint32_t) bytes before the length bytes of dotenv. */
esp_err_t pu8266_config_stage(char *blob, size_t length, uint32_t app_address);
char *pu8266_config_keep_tag(const char *text, const char *tag, size_t *length);
bool pu8266_origin(const char *url, size_t *length);
