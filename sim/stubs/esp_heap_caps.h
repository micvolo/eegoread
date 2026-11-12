#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#define MALLOC_CAP_EXEC (1 << 0)
#define MALLOC_CAP_32BIT (1 << 1)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_DMA (1 << 3)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT (1 << 12)
#define MALLOC_CAP_IRAM_8BIT (1 << 13)
#define MALLOC_CAP_RETENTION (1 << 14)
#define MALLOC_CAP_RTCRAM (1 << 15)
typedef struct {
  size_t total_free_bytes;
  size_t total_allocated_bytes;
  size_t largest_free_block;
  size_t minimum_free_bytes;
  size_t allocated_blocks;
  size_t free_blocks;
  size_t total_blocks;
} multi_heap_info_t;
#ifdef __cplusplus
extern "C" {
#endif
static inline void* heap_caps_malloc(size_t n, uint32_t) { return malloc(n); }
static inline void* heap_caps_calloc(size_t c, size_t n, uint32_t) { return calloc(c, n); }
static inline void* heap_caps_realloc(void* p, size_t n, uint32_t) { return realloc(p, n); }
static inline void* heap_caps_malloc_prefer(size_t n, size_t, ...) { return malloc(n); }
static inline void* heap_caps_aligned_alloc(size_t a, size_t n, uint32_t) {
  void* p = 0;
  return posix_memalign(&p, a < sizeof(void*) ? sizeof(void*) : a, n) == 0 ? p : 0;
}
static inline void heap_caps_free(void* p) { free(p); }
static inline size_t heap_caps_get_free_size(uint32_t caps) {
  return (caps & MALLOC_CAP_SPIRAM) ? 8u << 20 : 300u << 10;
}
static inline size_t heap_caps_get_total_size(uint32_t caps) {
  return (caps & MALLOC_CAP_SPIRAM) ? 8u << 20 : 400u << 10;
}
static inline size_t heap_caps_get_minimum_free_size(uint32_t caps) { return heap_caps_get_free_size(caps); }
static inline size_t heap_caps_get_largest_free_block(uint32_t caps) {
  return (caps & MALLOC_CAP_SPIRAM) ? 4u << 20 : 120u << 10;
}
static inline void heap_caps_get_info(multi_heap_info_t* i, uint32_t caps) {
  i->total_free_bytes = heap_caps_get_free_size(caps);
  i->total_allocated_bytes = 0;
  i->largest_free_block = heap_caps_get_largest_free_block(caps);
  i->minimum_free_bytes = i->total_free_bytes;
  i->allocated_blocks = i->free_blocks = i->total_blocks = 0;
}
static inline int heap_caps_check_integrity_all(int) { return 1; }
static inline size_t esp_get_free_heap_size(void) { return 300u << 10; }
static inline size_t esp_get_minimum_free_heap_size(void) { return 250u << 10; }
static inline size_t esp_get_free_internal_heap_size(void) { return 300u << 10; }
static inline int esp_ptr_external_ram(const void*) { return 0; }
static inline int esp_ptr_internal(const void*) { return 1; }
static inline void* ps_malloc(size_t n) { return malloc(n); }
static inline void* ps_calloc(size_t c, size_t n) { return calloc(c, n); }
static inline void* ps_realloc(void* p, size_t n) { return realloc(p, n); }
static inline int psramFound(void) { return 1; }
#ifdef __cplusplus
}
#endif
