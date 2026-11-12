#pragma once
// Host simulator: AES is not available (protected books are not simulated).
#include <stdint.h>
#ifndef INVALID_DEVID
#define INVALID_DEVID -2
#endif
#define AES_ENCRYPTION 0
#define AES_DECRYPTION 1
#define AES_BLOCK_SIZE 16
typedef struct {
  uint8_t pad[1024];
} Aes;
static inline int wc_AesInit(Aes*, void*, int) { return -1; }
static inline void wc_AesFree(Aes*) {}
static inline int wc_AesGcmSetKey(Aes*, const uint8_t*, uint32_t) { return -1; }
static inline int wc_AesGcmEncrypt(Aes*, uint8_t*, const uint8_t*, uint32_t, const uint8_t*, uint32_t, uint8_t*,
                                   uint32_t, const uint8_t*, uint32_t) {
  return -1;
}
static inline int wc_AesGcmDecrypt(Aes*, uint8_t*, const uint8_t*, uint32_t, const uint8_t*, uint32_t, const uint8_t*,
                                   uint32_t, const uint8_t*, uint32_t) {
  return -1;
}
static inline int wc_AesSetKey(Aes*, const uint8_t*, uint32_t, const uint8_t*, int) { return -1; }
static inline int wc_AesCbcEncrypt(Aes*, uint8_t*, const uint8_t*, uint32_t) { return -1; }
static inline int wc_AesCbcDecrypt(Aes*, uint8_t*, const uint8_t*, uint32_t) { return -1; }
