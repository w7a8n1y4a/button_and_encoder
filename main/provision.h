#pragma once

#include <stdbool.h>

#include "esp_err.h"

#define BUTTON_NVS_PARTITION "pepe_cfg"
#define BUTTON_NVS_NAMESPACE "pepeunit"
#define BUTTON_ENV_KEY "dotenv"
#define BUTTON_ENV_MAX_BYTES 16384u

typedef struct {
    bool allow_http;
    bool mqtt_tls;
} button_boot_options_t;

esp_err_t button_provision(button_boot_options_t *options);
