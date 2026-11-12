#pragma once
// Host simulator: a network client that never connects.
#include "Client.h"
class NetworkClient : public Client {
 public:
  using Print::write;
  int connect(IPAddress, uint16_t) override { return 0; }
  int connect(const char*, uint16_t) override { return 0; }
  int connect(IPAddress, uint16_t, int32_t) { return 0; }
  int connect(const char*, uint16_t, int32_t) { return 0; }
  size_t write(uint8_t) override { return 0; }
  size_t write(const uint8_t*, size_t) override { return 0; }
  int available() override { return 0; }
  int read() override { return -1; }
  int read(uint8_t*, size_t) override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  void stop() override {}
  uint8_t connected() override { return 0; }
  operator bool() override { return false; }
  void setTimeout(uint32_t) {}
  void setConnectionTimeout(uint32_t) {}
  void setNoDelay(bool) {}
  int fd() const { return -1; }
  IPAddress remoteIP() const { return IPAddress(); }
};
using WiFiClient = NetworkClient;
