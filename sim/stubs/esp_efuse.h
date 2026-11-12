#pragma once
#include <stddef.h>
#include <string.h>

#include "esp_err.h"
typedef struct {
  int unused;
} esp_efuse_desc_t;
static inline esp_err_t esp_efuse_read_field_blob(const esp_efuse_desc_t**, void* dst, size_t bits) {
  memset(dst, 0, (bits + 7) / 8);
  return ESP_OK;
}
