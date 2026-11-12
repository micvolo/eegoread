#pragma once
#include <stddef.h>
#include <stdint.h>
#define MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL -0x002A
#define MBEDTLS_ERR_BASE64_INVALID_CHARACTER -0x002C
static inline int mbedtls_base64_decode(unsigned char* dst, size_t dlen, size_t* olen, const unsigned char* src,
                                        size_t slen) {
  auto val = [](unsigned char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
  };
  size_t n = 0;
  uint32_t acc = 0;
  int bits = 0;
  size_t need = 0;
  for (size_t i = 0; i < slen; ++i) {
    if (src[i] == '=' || src[i] == '\r' || src[i] == '\n') continue;
    if (val(src[i]) < 0) return MBEDTLS_ERR_BASE64_INVALID_CHARACTER;
    bits += 6;
    if (bits >= 8) {
      need++;
      bits -= 8;
    }
  }
  *olen = need;
  if (!dst || dlen < need) return MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL;
  bits = 0;
  for (size_t i = 0; i < slen; ++i) {
    const int v = val(src[i]);
    if (v < 0) continue;
    acc = (acc << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      dst[n++] = (unsigned char)((acc >> bits) & 0xFF);
    }
  }
  *olen = n;
  return 0;
}
