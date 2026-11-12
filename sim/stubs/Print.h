#pragma once
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "WString.h"

#ifndef DEC
#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2
#endif

class Print;
class Printable {
 public:
  virtual ~Printable() = default;
  virtual size_t printTo(Print& p) const = 0;
};

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t b) = 0;
  virtual size_t write(const uint8_t* buf, size_t n) {
    size_t w = 0;
    while (n--) w += write(*buf++);
    return w;
  }
  size_t write(const char* s) { return s ? write(reinterpret_cast<const uint8_t*>(s), strlen(s)) : 0; }
  size_t write(const char* s, size_t n) { return write(reinterpret_cast<const uint8_t*>(s), n); }
  virtual int availableForWrite() { return 0; }
  virtual void flush() {}

  size_t print(const char* s) { return write(s); }
  size_t print(const String& s) { return write(s.c_str(), s.length()); }
  size_t print(const __FlashStringHelper* s) { return write(reinterpret_cast<const char*>(s)); }
  size_t print(char c) { return write(static_cast<uint8_t>(c)); }
  size_t print(int v, int base = DEC) { return print(String(v, static_cast<unsigned char>(base))); }
  size_t print(unsigned int v, int base = DEC) { return print(String(v, static_cast<unsigned char>(base))); }
  size_t print(long v, int base = DEC) { return print(String(v, static_cast<unsigned char>(base))); }
  size_t print(unsigned long v, int base = DEC) { return print(String(v, static_cast<unsigned char>(base))); }
  size_t print(long long v) { return print(String(v)); }
  size_t print(unsigned long long v) { return print(String(v)); }
  size_t print(unsigned char v, int base = DEC) { return print(static_cast<unsigned int>(v), base); }
  size_t print(double v, int digits = 2) { return print(String(v, static_cast<unsigned int>(digits))); }
  size_t println() { return write("\r\n"); }
  template <typename T>
  size_t println(const T& v) {
    size_t n = print(v);
    return n + println();
  }
  template <typename T>
  size_t println(const T& v, int f) {
    size_t n = print(v, f);
    return n + println();
  }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    va_list ap;
    va_start(ap, fmt);
    size_t n = vprintf(fmt, ap);
    va_end(ap);
    return n;
  }
  size_t vprintf(const char* fmt, va_list ap) {
    char stackBuf[256];
    va_list copy;
    va_copy(copy, ap);
    int len = vsnprintf(stackBuf, sizeof(stackBuf), fmt, copy);
    va_end(copy);
    if (len < 0) return 0;
    if (static_cast<size_t>(len) < sizeof(stackBuf)) return write(stackBuf, len);
    std::string big(len + 1, '\0');
    vsnprintf(big.data(), big.size(), fmt, ap);
    return write(big.data(), len);
  }
};

#include "Stream.h"
