#pragma once
#include <Print.h>

class Stream : public Print {
 public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() { return -1; }
  void setTimeout(unsigned long ms) { timeout_ = ms; }
  unsigned long getTimeout() const { return timeout_; }
  size_t readBytes(uint8_t* buf, size_t n) {
    size_t got = 0;
    while (got < n) {
      int c = read();
      if (c < 0) break;
      buf[got++] = static_cast<uint8_t>(c);
    }
    return got;
  }
  size_t readBytes(char* buf, size_t n) { return readBytes(reinterpret_cast<uint8_t*>(buf), n); }
  String readString() {
    String s;
    int c;
    while ((c = read()) >= 0) s += static_cast<char>(c);
    return s;
  }
  String readStringUntil(char term) {
    String s;
    int c;
    while ((c = read()) >= 0 && c != term) s += static_cast<char>(c);
    return s;
  }
  bool find(const char*) { return false; }

 protected:
  unsigned long timeout_ = 1000;
};
