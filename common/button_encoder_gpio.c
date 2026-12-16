// SPDX-License-Identifier: AGPL-3.0-only
#include "button_encoder_gpio.h"

#include <stddef.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

#ifdef BUTTON_ENCODER_ESP8266
#include "esp8266/gpio_register.h"
#define lock_capture() portENTER_CRITICAL()
#define unlock_capture() portEXIT_CRITICAL()
#define lock_capture_isr() ((void)0)
#define unlock_capture_isr() ((void)0)
extern uint32_t xthal_get_ccount(void);
static volatile uint32_t edge_cycles;
static volatile bool edge_recorded;
#else
static portMUX_TYPE gpio_lock = portMUX_INITIALIZER_UNLOCKED;
#define lock_capture() portENTER_CRITICAL(&gpio_lock)
#define unlock_capture() portEXIT_CRITICAL(&gpio_lock)
#define lock_capture_isr() portENTER_CRITICAL_ISR(&gpio_lock)
#define unlock_capture_isr() portEXIT_CRITICAL_ISR(&gpio_lock)
#endif

static button_encoder_config_t active_config;
static button_encoder_gesture_t gesture;
static volatile button_encoder_rotation_t rotation;
static volatile uint32_t changed_at;
static volatile bool pressed;
static bool capturing;
static unsigned attached;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void button_encoder_resolve_pins(button_encoder_config_t *config)
{
#ifdef BUTTON_ENCODER_ESP8266
    const int button = 14, clk = 12, dt = 13;
#elif CONFIG_IDF_TARGET_ESP32
    const int button = 25, clk = 27, dt = 26;
#elif CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3
    const int button = 4, clk = 6, dt = 5;
#elif CONFIG_IDF_TARGET_ESP32S31
    const int button = 4, clk = 3, dt = 2;
#elif CONFIG_IDF_TARGET_ESP32C6
    const int button = 18, clk = 19, dt = 20;
#else
    const int button = 4, clk = 5, dt = 6;
#endif
    if (config->button_gpio == -1) config->button_gpio = button;
    if (config->clk_gpio == -1) config->clk_gpio = clk;
    if (config->dt_gpio == -1) config->dt_gpio = dt;
}

bool button_encoder_gpio_valid(int gpio)
{
#ifdef BUTTON_ENCODER_ESP8266
    /* Flash uses GPIO6–11, and the RTC pin GPIO16 has no pull-up or GPIO interrupt. */
    return (gpio >= 0 && gpio <= 5) || (gpio >= 12 && gpio <= 15);
#else
    if (gpio < 0 || gpio >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO(gpio)) {
        return false;
    }
#if CONFIG_IDF_TARGET_ESP32
    /* GPIO34–39 do not provide internal pull-ups on the original ESP32. */
    return gpio < 34;
#else
    return true;
#endif
#endif
}

static void IRAM_ATTR button_edge(void *context)
{
    (void)context;
    lock_capture_isr();
    if (capturing) {
#ifdef BUTTON_ENCODER_ESP8266
        const bool next_pressed = (GPIO_REG_READ(GPIO_IN_ADDRESS) & (1u << active_config.button_gpio)) == 0;
#else
        const bool next_pressed = gpio_get_level(active_config.button_gpio) == 0;
#endif
        if (pressed != next_pressed) {
            pressed = next_pressed;
#ifdef BUTTON_ENCODER_ESP8266
            edge_cycles = xthal_get_ccount();
            edge_recorded = true;
#else
            changed_at = now_ms();
#endif
        }
    }
    unlock_capture_isr();
}

static void IRAM_ATTR rotation_edge(void *context)
{
    (void)context;
    lock_capture_isr();
    if (capturing && active_config.encoder_enabled) {
#ifdef BUTTON_ENCODER_ESP8266
        const uint32_t levels = GPIO_REG_READ(GPIO_IN_ADDRESS);
        const bool clk = (levels & (1u << active_config.clk_gpio)) != 0;
        const bool dt = (levels & (1u << active_config.dt_gpio)) != 0;
#else
        const bool clk = gpio_get_level(active_config.clk_gpio) != 0;
        const bool dt = gpio_get_level(active_config.dt_gpio) != 0;
#endif
        button_encoder_rotation_edge(&rotation, clk, dt);
    }
    unlock_capture_isr();
}

static void stop_capture(void)
{
    const int pins[] = {active_config.button_gpio, active_config.clk_gpio, active_config.dt_gpio};
    lock_capture();
    capturing = false;
    unlock_capture();
    for (unsigned i = 0; i < attached; ++i) {
        gpio_isr_handler_remove(pins[i]);
    }
    const unsigned count = active_config.encoder_enabled ? 3 : 1;
    for (unsigned i = 0; i < count; ++i) {
        gpio_set_direction(pins[i], GPIO_MODE_DISABLE);
        gpio_set_pull_mode(pins[i], GPIO_FLOATING);
    }
    attached = 0;
}

static esp_err_t start_capture(const button_encoder_config_t *config)
{
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    const int pins[] = {config->button_gpio, config->clk_gpio, config->dt_gpio};
    const unsigned count = config->encoder_enabled ? 3 : 1;
    uint64_t mask = 0;
    for (unsigned i = 0; i < count; ++i) {
        mask |= UINT64_C(1) << pins[i];
    }
    const gpio_config_t input = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    err = gpio_config(&input);
    if (err != ESP_OK) {
        return err;
    }
    lock_capture();
    active_config = *config;
    unlock_capture();

    for (unsigned i = 0; i < count; ++i) {
        err = gpio_isr_handler_add(pins[i], i == 0 ? button_edge : rotation_edge, NULL);
        if (err == ESP_OK) {
            ++attached;
            err = gpio_set_intr_type(pins[i], GPIO_INTR_ANYEDGE);
        }
        if (err != ESP_OK) {
            stop_capture();
            return err;
        }
    }
    lock_capture();
    pressed = gpio_get_level(config->button_gpio) == 0;
    changed_at = now_ms();
#ifdef BUTTON_ENCODER_ESP8266
    edge_recorded = false;
#endif
    gesture = (button_encoder_gesture_t){.stable = pressed};
    rotation = (button_encoder_rotation_t){0};
    if (config->encoder_enabled) {
        rotation.phase = (gpio_get_level(config->clk_gpio) << 1) | gpio_get_level(config->dt_gpio);
    }
    capturing = true;
    unlock_capture();
    return ESP_OK;
}

esp_err_t button_encoder_configure(const button_encoder_config_t *config)
{
    if (!button_encoder_gpio_valid(config->button_gpio) ||
        (config->encoder_enabled &&
         (!button_encoder_gpio_valid(config->clk_gpio) ||
          !button_encoder_gpio_valid(config->dt_gpio) ||
          config->clk_gpio == config->dt_gpio || config->button_gpio == config->clk_gpio ||
          config->button_gpio == config->dt_gpio))) {
        return ESP_ERR_INVALID_ARG;
    }
    const bool was_capturing = capturing;
    const button_encoder_config_t previous = active_config;
    if (was_capturing) {
        stop_capture();
    }
    const esp_err_t err = start_capture(config);
    if (err != ESP_OK && was_capturing) {
        (void)start_capture(&previous);
    }
    return err;
}

bool button_encoder_is_ready(void)
{
    return capturing;
}

void button_encoder_poll(button_encoder_emit_t emit, void *context)
{
    if (!capturing) {
        return;
    }
    lock_capture();
    const button_encoder_turns_t turns = rotation.turns;
    rotation.turns = (button_encoder_turns_t){0};
    const bool sampled_pressed = pressed;
    const uint32_t time = now_ms();
#ifdef BUTTON_ENCODER_ESP8266
    /* Translate recent edges in task context because esp_timer_get_time lives in flash. */
    if (edge_recorded) {
        const uint32_t elapsed_cycles = xthal_get_ccount() - edge_cycles;
        changed_at = time - elapsed_cycles / (CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ * 1000u);
        edge_recorded = false;
    }
#endif
    const uint32_t sampled_at = changed_at;
    unlock_capture();

    for (uint8_t i = 0; i < turns.count; ++i) {
        emit(context, (turns.right & (1u << i)) ? BUTTON_ENCODER_RIGHT : BUTTON_ENCODER_LEFT);
    }
    button_encoder_gesture_poll(&gesture, &active_config, sampled_pressed, sampled_at,
                                time, emit, context);
}
