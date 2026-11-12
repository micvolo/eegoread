#pragma once
#include <CommonCrypto/CommonDigest.h>
#include <stdint.h>
#define WC_SHA256_DIGEST_SIZE 32
#define WC_SHA_DIGEST_SIZE 20
static inline int wc_Sha256Hash(const uint8_t* data, uint32_t len, uint8_t* out) {
  CC_SHA256(data, len, out);
  return 0;
}
static inline int wc_ShaHash(const uint8_t* data, uint32_t len, uint8_t* out) {
  CC_SHA1(data, len, out);
  return 0;
}
