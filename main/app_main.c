// SPDX-License-Identifier: AGPL-3.0-only
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "button_encoder_gpio.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "provision.h"
#include "pu_client.h"

#define INPUT_POLL_MS 10
#define ACTION_QUEUE_LENGTH 16
#define MESSAGE_MAX_BYTES 256
#define OTA_CONFIRM_RETRY_MS UINT32_C(10000)

typedef struct {
    pu_client_t *client;
    button_boot_options_t boot;
    TaskHandle_t input_task;
    QueueHandle_t actions;
    bool queue_full;
} button_app_t;

static const struct {
    const char *env;
    const char *output;
} action_messages[BUTTON_ENCODER_ACTION_COUNT] = {
    [BUTTON_ENCODER_ONE] = {"ONE_CLICK_MESSAGE", "button_one_click_message"},
    [BUTTON_ENCODER_DOUBLE] = {"DOUBLE_CLICK_MESSAGE", "button_double_click_message"},
    [BUTTON_ENCODER_LONG] = {"LONG_PRESS_MESSAGE", "button_long_press_message"},
    [BUTTON_ENCODER_RIGHT] = {"RIGHT_ROTATE_MESSAGE", "encoder_right_rotate_message"},
    [BUTTON_ENCODER_LEFT] = {"LEFT_ROTATE_MESSAGE", "encoder_left_rotate_message"},
};

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void button_log(pu_client_t *client, pu_log_level_t level, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

static void button_log(pu_client_t *client, pu_log_level_t level, const char *format, ...)
{
    char message[144];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    if (client) {
        pu_client_log(client, level, "button_encoder: %s", message);
        return;
    }
    printf("%lld ms CRITICAL button_encoder: %s\n",
           (long long)(esp_timer_get_time() / 1000), message);
}

static bool read_int(pu_client_t *client, const char *key, int fallback,
                     int minimum, int maximum, int *result)
{
    int64_t value = fallback;
    const esp_err_t err = pu_client_env_get_int64(client, key, &value);
    if ((err != ESP_OK && err != ESP_ERR_NOT_FOUND) || value < minimum || value > maximum) {
        button_log(client, PU_LOG_ERROR, "%s must be in %d..%d", key, minimum, maximum);
        return false;
    }
    *result = (int)value;
    return true;
}

static bool read_settings(pu_client_t *client, button_encoder_config_t *settings)
{
    *settings = (button_encoder_config_t){
        .encoder_enabled = true, .clk_gpio = -1, .dt_gpio = -1,
    };
    esp_err_t err = pu_client_env_get_bool(client, "FF_ENCODER_ENABLE", &settings->encoder_enabled);
    if (err != ESP_OK && err != ESP_ERR_NOT_FOUND) {
        button_log(client, PU_LOG_ERROR, "FF_ENCODER_ENABLE must be a boolean");
        return false;
    }
    int debounce, double_click, long_press;
    if (!read_int(client, "BUTTON_DEBOUNCE_TIME", 20, 1, 1000, &debounce) ||
        !read_int(client, "BUTTON_DOUBLE_CLICK_TIME", 250, 1, 10000, &double_click) ||
        !read_int(client, "BUTTON_LONG_PRESS_TIME", 400, 1, 10000, &long_press) ||
        !read_int(client, "PIN_BUTTON", -1, -1, 63, &settings->button_gpio)) {
        return false;
    }
    if (settings->encoder_enabled &&
        (!read_int(client, "PIN_ENCODER_CLK", -1, -1, 63, &settings->clk_gpio) ||
         !read_int(client, "PIN_ENCODER_DT", -1, -1, 63, &settings->dt_gpio))) {
        return false;
    }
    button_encoder_resolve_pins(settings);
    if (!button_encoder_gpio_valid(settings->button_gpio) ||
        (settings->encoder_enabled &&
         (!button_encoder_gpio_valid(settings->clk_gpio) ||
          !button_encoder_gpio_valid(settings->dt_gpio) ||
          settings->button_gpio == settings->clk_gpio ||
          settings->button_gpio == settings->dt_gpio || settings->clk_gpio == settings->dt_gpio))) {
        button_log(client, PU_LOG_ERROR, "Use distinct input GPIOs with pull-ups on %s",
                   CONFIG_IDF_TARGET);
        return false;
    }
    settings->debounce_ms = (uint16_t)debounce;
    settings->double_click_ms = (uint16_t)double_click;
    settings->long_press_ms = (uint16_t)long_press;
    return true;
}

static bool same_settings(const button_encoder_config_t *a, const button_encoder_config_t *b)
{
    return a->button_gpio == b->button_gpio && a->clk_gpio == b->clk_gpio &&
           a->dt_gpio == b->dt_gpio && a->encoder_enabled == b->encoder_enabled &&
           a->debounce_ms == b->debounce_ms && a->double_click_ms == b->double_click_ms &&
           a->long_press_ms == b->long_press_ms;
}

static bool apply_settings(button_app_t *app, button_encoder_config_t *settings, bool ready)
{
    button_encoder_config_t next;
    if (!read_settings(app->client, &next) || (ready && same_settings(settings, &next))) {
        return ready;
    }
    esp_err_t err = button_encoder_configure(&next);
    if (err != ESP_OK) {
        button_log(app->client, PU_LOG_ERROR, "GPIO setup failed: %s", esp_err_to_name(err));
        return button_encoder_is_ready();
    }
    *settings = next;
    button_log(app->client, PU_LOG_INFO, "Button configuration applied (encoder %s)",
               next.encoder_enabled ? "enabled" : "disabled");
    return true;
}

static void on_config_reloaded(pu_client_t *client, bool env, bool topics, void *context)
{
    (void)client;
    (void)topics;
    button_app_t *app = context;
    if (env) {
        xTaskNotifyGive(app->input_task);
    }
}

static bool transport_mode_changed(const button_app_t *app)
{
    char scheme[6] = "https";
    int64_t port = 1883;
    (void)pu_client_env_get_string(app->client, "PU_HTTP_TYPE", scheme, sizeof(scheme));
    (void)pu_client_env_get_int64(app->client, "PU_MQTT_PORT", &port);
    return (strcmp(scheme, "http") == 0) != app->boot.allow_http ||
           (port == 8883) != app->boot.mqtt_tls;
}

static bool confirm_firmware(pu_client_t *client)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
        const esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
        if (err != ESP_OK) {
            button_log(client, PU_LOG_ERROR, "OTA confirmation failed: %s", esp_err_to_name(err));
            return false;
        }
    }
    return true;
}

static void publish(pu_client_t *client, const char *topic, const char *text)
{
    const esp_err_t err = pu_client_publish_to_topics(client, topic, text);
    if (err != ESP_OK && err != ESP_ERR_NOT_FOUND) {
        button_log(client, PU_LOG_DEBUG, "Publication on %s failed: %s", topic, esp_err_to_name(err));
    }
}

static void publish_action(pu_client_t *client, button_encoder_action_t action)
{
    publish(client, "encoder_action", button_encoder_action_names[action]);

    char message[MESSAGE_MAX_BYTES + 1];
    const char *key = action_messages[action].env;
    const esp_err_t err = pu_client_env_get_string(client, key, message, sizeof(message));
    if (err == ESP_OK) {
        publish(client, action_messages[action].output, message);
    } else if (err == ESP_ERR_INVALID_SIZE) {
        button_log(client, PU_LOG_WARNING, "%s exceeds %d bytes", key, MESSAGE_MAX_BYTES);
    }
}

static void publish_actions(void *context)
{
    const button_app_t *app = context;
    for (;;) {
        button_encoder_action_t action;
        if (xQueueReceive(app->actions, &action, portMAX_DELAY) == pdTRUE &&
            pu_client_is_connected(app->client)) {
            publish_action(app->client, action);
        }
    }
}

static void queue_action(void *context, button_encoder_action_t action)
{
    button_app_t *app = context;
    if (!pu_client_is_connected(app->client)) {
        return;
    }
    const bool full = xQueueSend(app->actions, &action, 0) != pdTRUE;
    if (full && !app->queue_full) {
        button_log(app->client, PU_LOG_WARNING, "Action queue full");
    }
    app->queue_full = full;
}

static void run_button(button_app_t *app)
{
    button_encoder_config_t settings = {0};
    bool reload = true, ready = false, was_connected = false, confirmed = false;
    uint32_t confirm_at = now_ms();
    for (;;) {
        if (reload) {
            if (transport_mode_changed(app)) {
                button_log(app->client, PU_LOG_CRITICAL, "Transport settings changed; restarting");
                esp_restart();
            }
            ready = apply_settings(app, &settings, ready);
        }
        const bool connected = pu_client_is_connected(app->client);
        if (was_connected && !connected) {
            xQueueReset(app->actions);
            app->queue_full = false;
        }
        was_connected = connected;
        if (ready) {
            button_encoder_poll(queue_action, app);
        }
        const uint32_t now = now_ms();
        if (connected && ready && !confirmed && (int32_t)(now - confirm_at) >= 0) {
            confirmed = confirm_firmware(app->client);
            confirm_at = now + OTA_CONFIRM_RETRY_MS;
        }
        const TickType_t poll_ticks = pdMS_TO_TICKS(INPUT_POLL_MS);
        reload = ulTaskNotifyTake(pdTRUE, poll_ticks ? poll_ticks : 1) != 0;
    }
}

void app_main(void)
{
    static button_app_t app;
    esp_err_t err = nvs_flash_init();
    if (err == ESP_OK) {
        err = button_provision(&app.boot);
    }
    if (err != ESP_OK) {
        button_log(NULL, PU_LOG_CRITICAL, "Could not load Pepeunit .env: %s", esp_err_to_name(err));
        return;
    }
    app.input_task = xTaskGetCurrentTaskHandle();
    app.actions = xQueueCreate(ACTION_QUEUE_LENGTH, sizeof(button_encoder_action_t));
    if (!app.actions) {
        button_log(NULL, PU_LOG_CRITICAL, "Could not allocate action queue");
        return;
    }
    pu_client_config_t sdk = PU_CLIENT_CONFIG_DEFAULT();
    sdk.nvs_partition = BUTTON_NVS_PARTITION;
    sdk.nvs_namespace = BUTTON_NVS_NAMESPACE;
    sdk.env_key = BUTTON_ENV_KEY;
    sdk.env_max_bytes = BUTTON_ENV_MAX_BYTES;
    sdk.manage_wifi = true;
    sdk.allow_plain_http = app.boot.allow_http;
    sdk.mqtt_tls = app.boot.mqtt_tls;
    sdk.skip_same_version = false;
    sdk.minimum_log_level = PU_LOG_INFO;
    sdk.callbacks.on_config_reloaded = on_config_reloaded;
    sdk.callbacks.context = &app;
    err = pu_client_create(&sdk, &app.client);
    if (err == ESP_OK) {
        err = pu_client_start(app.client);
    }
    if (err == ESP_OK) {
        const BaseType_t started = xTaskCreate(publish_actions, "button_actions", 4096, &app, 3, NULL);
        err = started == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
    }
    if (err == ESP_OK) {
        button_log(app.client, PU_LOG_INFO, "Pepeunit button and encoder started");
        run_button(&app);
    }
    button_log(app.client, PU_LOG_CRITICAL, "Pepeunit startup failed: %s", esp_err_to_name(err));
    if (app.client) {
        pu_client_destroy(app.client);
    }
    vQueueDelete(app.actions);
}
