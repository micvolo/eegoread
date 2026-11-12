#pragma once
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
typedef enum {
  ESP_SLEEP_WAKEUP_UNDEFINED,
  ESP_SLEEP_WAKEUP_ALL,
  ESP_SLEEP_WAKEUP_EXT0,
  ESP_SLEEP_WAKEUP_EXT1,
  ESP_SLEEP_WAKEUP_TIMER,
  ESP_SLEEP_WAKEUP_TOUCHPAD,
  ESP_SLEEP_WAKEUP_ULP,
  ESP_SLEEP_WAKEUP_GPIO,
  ESP_SLEEP_WAKEUP_UART,
} esp_sleep_source_t;
typedef esp_sleep_source_t esp_sleep_wakeup_cause_t;
typedef enum { ESP_GPIO_WAKEUP_GPIO_LOW = 0, ESP_GPIO_WAKEUP_GPIO_HIGH = 1 } esp_deepsleep_gpio_wake_up_mode_t;
typedef enum {
  ESP_EXT1_WAKEUP_ANY_LOW = 0,
  ESP_EXT1_WAKEUP_ANY_HIGH = 1,
  ESP_EXT1_WAKEUP_ALL_LOW = 2
} esp_sleep_ext1_wakeup_mode_t;
#ifdef __cplusplus
extern "C" {
#endif
static inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause(void) { return ESP_SLEEP_WAKEUP_UNDEFINED; }
static inline void esp_sleep_config_gpio_isolate(void) {}
static inline esp_err_t esp_sleep_disable_wakeup_source(esp_sleep_source_t) { return ESP_OK; }
static inline esp_err_t esp_sleep_enable_gpio_wakeup(void) { return ESP_OK; }
static inline esp_err_t esp_sleep_enable_timer_wakeup(uint64_t) { return ESP_OK; }
static inline esp_err_t esp_sleep_enable_ext0_wakeup(int, int) { return ESP_OK; }
static inline esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t, int) { return ESP_OK; }
static inline esp_err_t esp_sleep_enable_ext1_wakeup_io(uint64_t, int) { return ESP_OK; }
static inline esp_err_t esp_deep_sleep_enable_gpio_wakeup(uint64_t, int) { return ESP_OK; }
static inline esp_err_t esp_sleep_pd_config(int, int) { return ESP_OK; }
void esp_deep_sleep_start(void) __attribute__((noreturn));
static inline esp_err_t esp_light_sleep_start(void) { return ESP_OK; }
#ifdef __cplusplus
}
#endif
