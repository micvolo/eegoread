#pragma once
#include <stdint.h>

#include "WString.h"
class IPAddress {
 public:
  IPAddress() = default;
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : v_{a, b, c, d} {}
  explicit IPAddress(uint32_t v) : v_{uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)} {}
  String toString() const {
    char buf[16];
    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", v_[0], v_[1], v_[2], v_[3]);
    return String(buf);
  }
  uint8_t operator[](int i) const { return v_[i]; }
  operator uint32_t() const { return v_[0] | (v_[1] << 8) | (v_[2] << 16) | (uint32_t(v_[3]) << 24); }
  bool operator==(const IPAddress& o) const { return uint32_t(*this) == uint32_t(o); }

 private:
  uint8_t v_[4] = {0, 0, 0, 0};
};
static const IPAddress INADDR_NONE_IP(0, 0, 0, 0);
