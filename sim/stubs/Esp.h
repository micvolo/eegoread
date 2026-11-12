#pragma once
#include <stdint.h>

#include "esp_heap_caps.h"
#include "esp_system.h"
class EspClass {
 public:
  uint32_t getFreeHeap() { return 300u << 10; }
  uint32_t getHeapSize() { return 400u << 10; }
  uint32_t getMinFreeHeap() { return 250u << 10; }
  uint32_t getMaxAllocHeap() { return 120u << 10; }
  uint32_t getFreePsram() { return 8u << 20; }
  uint32_t getPsramSize() { return 8u << 20; }
  uint32_t getCpuFreqMHz() { return 240; }
  const char* getChipModel() { return "ESP32-S3 (sim)"; }
  uint8_t getChipRevision() { return 0; }
  uint32_t getFlashChipSize() { return 16u << 20; }
  const char* getSdkVersion() { return "sim"; }
  void restart() { esp_restart(); }
  uint64_t getEfuseMac() { return 0x0000AABBCCDDEEFFull; }
};
extern EspClass ESP;
