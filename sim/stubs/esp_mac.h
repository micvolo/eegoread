#pragma once
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
typedef enum { ESP_MAC_WIFI_STA, ESP_MAC_WIFI_SOFTAP, ESP_MAC_BT, ESP_MAC_ETH } esp_mac_type_t;
static inline esp_err_t esp_read_mac(uint8_t* mac, esp_mac_type_t) {
  static const uint8_t m[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  memcpy(mac, m, 6);
  return ESP_OK;
}
static inline esp_err_t esp_efuse_mac_get_default(uint8_t* mac) { return esp_read_mac(mac, ESP_MAC_WIFI_STA); }
