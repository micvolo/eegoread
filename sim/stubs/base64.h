#pragma once
#include <Arduino.h>
class base64 {
 public:
  static String encode(const uint8_t* data, size_t length) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < length; i += 3) {
      uint32_t n = uint32_t(data[i]) << 16;
      if (i + 1 < length) n |= uint32_t(data[i + 1]) << 8;
      if (i + 2 < length) n |= data[i + 2];
      out += t[(n >> 18) & 63];
      out += t[(n >> 12) & 63];
      out += i + 1 < length ? t[(n >> 6) & 63] : '=';
      out += i + 2 < length ? t[n & 63] : '=';
    }
    return String(out.c_str(), out.size());
  }
  static String encode(const String& s) { return encode(reinterpret_cast<const uint8_t*>(s.c_str()), s.length()); }
};
