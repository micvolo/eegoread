#pragma once
#include <Arduino.h>
#include <CommonCrypto/CommonDigest.h>
class MD5Builder {
 public:
  void begin() { CC_MD5_Init(&ctx_); }
  void add(const uint8_t* data, size_t len) { CC_MD5_Update(&ctx_, data, static_cast<CC_LONG>(len)); }
  void add(const char* s) { add(reinterpret_cast<const uint8_t*>(s), strlen(s)); }
  void add(const String& s) { add(reinterpret_cast<const uint8_t*>(s.c_str()), s.length()); }
  void calculate() { CC_MD5_Final(digest_, &ctx_); }
  void getBytes(uint8_t* out) const { memcpy(out, digest_, 16); }
  void getChars(char* out) const {
    for (int i = 0; i < 16; ++i) sprintf(out + i * 2, "%02x", digest_[i]);
  }
  String toString() const {
    char buf[33];
    getChars(buf);
    return String(buf);
  }

 private:
  CC_MD5_CTX ctx_;
  uint8_t digest_[16] = {0};
};
