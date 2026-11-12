#pragma once
#include <stdint.h>

#include "esp_err.h"
typedef enum { WIFI_MODE_NULL = 0, WIFI_MODE_STA, WIFI_MODE_AP, WIFI_MODE_APSTA } wifi_mode_t;
typedef enum { WIFI_PS_NONE, WIFI_PS_MIN_MODEM, WIFI_PS_MAX_MODEM } wifi_ps_type_t;
typedef enum {
  WIFI_AUTH_OPEN = 0,
  WIFI_AUTH_WEP,
  WIFI_AUTH_WPA_PSK,
  WIFI_AUTH_WPA2_PSK,
  WIFI_AUTH_WPA_WPA2_PSK,
  WIFI_AUTH_WPA3_PSK
} wifi_auth_mode_t;
#ifdef __cplusplus
extern "C" {
#endif
static inline esp_err_t esp_wifi_stop(void) { return ESP_OK; }
static inline esp_err_t esp_wifi_set_ps(wifi_ps_type_t) { return ESP_OK; }
static inline esp_err_t esp_wifi_get_ps(wifi_ps_type_t* t) {
  *t = WIFI_PS_NONE;
  return ESP_OK;
}
static inline esp_err_t esp_wifi_set_max_tx_power(int8_t) { return ESP_OK; }
#ifdef __cplusplus
}
#endif
