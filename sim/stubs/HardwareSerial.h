#pragma once
#include <Stream.h>

#include <cstdio>

// Serial output goes to stderr and the simulator log buffer; no input.
size_t simSerialWrite(const uint8_t* buf, size_t n);
class HardwareSerial : public Stream {
 public:
  void begin(unsigned long, ...) {}
  void end() {}
  size_t write(uint8_t b) override { return simSerialWrite(&b, 1); }
  size_t write(const uint8_t* buf, size_t n) override { return simSerialWrite(buf, n); }
  using Print::write;
  int available() override { return 0; }
  int read() override { return -1; }
  int availableForWrite() override { return 4096; }
  void setTxTimeoutMs(uint32_t) {}
  void setDebugOutput(bool) {}
  operator bool() const { return true; }
};

using HWCDC = HardwareSerial;
using USBCDC = HardwareSerial;
extern HardwareSerial Serial;
extern HardwareSerial Serial0;
extern HardwareSerial Serial1;
