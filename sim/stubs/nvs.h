#pragma once
// Host simulator: NVS backed by Preferences (a file per namespace).
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
typedef uint32_t nvs_handle_t;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define NVS_NOT_FOUND ESP_ERR_NVS_NOT_FOUND
esp_err_t nvs_open(const char* ns, nvs_open_mode_t mode, nvs_handle_t* out);
esp_err_t nvs_get_blob(nvs_handle_t h, const char* key, void* out, size_t* len);
esp_err_t nvs_set_blob(nvs_handle_t h, const char* key, const void* value, size_t len);
static inline esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
static inline void nvs_close(nvs_handle_t) {}
