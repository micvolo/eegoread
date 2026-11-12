#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
typedef enum {
  ESP_PARTITION_TYPE_APP = 0,
  ESP_PARTITION_TYPE_DATA = 1,
  ESP_PARTITION_TYPE_ANY = 0xff
} esp_partition_type_t;
typedef enum {
  ESP_PARTITION_SUBTYPE_APP_FACTORY = 0,
  ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10,
  ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11,
  ESP_PARTITION_SUBTYPE_DATA_OTA = 0,
  ESP_PARTITION_SUBTYPE_ANY = 0xff
} esp_partition_subtype_t;
typedef struct {
  void* flash_chip;
  esp_partition_type_t type;
  esp_partition_subtype_t subtype;
  uint32_t address;
  uint32_t size;
  uint32_t erase_size;
  char label[17];
  bool encrypted;
  bool readonly;
} esp_partition_t;
typedef struct esp_partition_iterator_opaque_* esp_partition_iterator_t;
typedef uint32_t esp_partition_mmap_handle_t;
typedef enum { ESP_PARTITION_MMAP_DATA, ESP_PARTITION_MMAP_INST } esp_partition_mmap_memory_t;
typedef struct {
  uint8_t magic;
  uint8_t segment_count;
  uint8_t spi_mode;
  uint8_t spi_speed : 4;
  uint8_t spi_size : 4;
  uint32_t entry_addr;
  uint8_t pad[16];
} esp_image_header_t;
#define ESP_IMAGE_HEADER_MAGIC 0xE9
#ifdef __cplusplus
extern "C" {
#endif
static inline const esp_partition_t* esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t,
                                                              const char*) {
  return nullptr;
}
static inline esp_err_t esp_partition_read(const esp_partition_t*, size_t, void*, size_t) { return ESP_FAIL; }
static inline esp_err_t esp_partition_write(const esp_partition_t*, size_t, const void*, size_t) { return ESP_FAIL; }
static inline esp_err_t esp_partition_erase_range(const esp_partition_t*, size_t, size_t) { return ESP_FAIL; }
static inline esp_err_t esp_partition_mmap(const esp_partition_t*, size_t, size_t, esp_partition_mmap_memory_t,
                                           const void**, esp_partition_mmap_handle_t*) {
  return ESP_FAIL;
}
static inline void esp_partition_munmap(esp_partition_mmap_handle_t) {}
static inline esp_partition_iterator_t esp_partition_find(esp_partition_type_t, esp_partition_subtype_t, const char*) {
  return nullptr;
}
static inline const esp_partition_t* esp_partition_get(esp_partition_iterator_t) { return nullptr; }
static inline esp_partition_iterator_t esp_partition_next(esp_partition_iterator_t) { return nullptr; }
static inline void esp_partition_iterator_release(esp_partition_iterator_t) {}
#ifdef __cplusplus
}
#endif
