#pragma once
#include "esp_partition.h"
typedef uint32_t esp_ota_handle_t;
#define OTA_SIZE_UNKNOWN 0xffffffff
#define OTA_WITH_SEQUENTIAL_WRITES 0xfffffffe
typedef struct {
  uint32_t magic_word;
  uint32_t secure_version;
  uint32_t reserv1[2];
  char version[32];
  char project_name[32];
  char time[16];
  char date[16];
  char idf_ver[32];
  uint8_t app_elf_sha256[32];
} esp_app_desc_t;
#ifdef __cplusplus
extern "C" {
#endif
static inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) { return nullptr; }
static inline const esp_partition_t* esp_ota_get_running_partition(void) { return nullptr; }
static inline const esp_partition_t* esp_ota_get_boot_partition(void) { return nullptr; }
static inline esp_err_t esp_ota_begin(const esp_partition_t*, size_t, esp_ota_handle_t*) { return ESP_FAIL; }
static inline esp_err_t esp_ota_write(esp_ota_handle_t, const void*, size_t) { return ESP_FAIL; }
static inline esp_err_t esp_ota_end(esp_ota_handle_t) { return ESP_FAIL; }
static inline esp_err_t esp_ota_abort(esp_ota_handle_t) { return ESP_OK; }
static inline esp_err_t esp_ota_set_boot_partition(const esp_partition_t*) { return ESP_FAIL; }
static inline esp_err_t esp_ota_mark_app_valid_cancel_rollback(void) { return ESP_OK; }
static inline const esp_app_desc_t* esp_app_get_description(void) {
  static esp_app_desc_t d = {};
  return &d;
}
static inline esp_err_t esp_ota_get_partition_description(const esp_partition_t*, esp_app_desc_t*) { return ESP_FAIL; }
#ifdef __cplusplus
}
#endif
