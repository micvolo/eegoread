#pragma once
// Host simulator: the slice of the Arduino core CrossPoint uses.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#ifdef __cplusplus
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <string>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pgmspace.h"

#define HIGH 1
#define LOW 0
#define INPUT 0x01
#define OUTPUT 0x03
#define PULLUP 0x04
#define INPUT_PULLUP 0x05
#define PULLDOWN 0x08
#define INPUT_PULLDOWN 0x09
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03

#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif

typedef uint8_t byte;
typedef bool boolean;

unsigned long millis();
unsigned long micros();
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
void yield();
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t) { return LOW; }
inline uint16_t analogRead(uint8_t) { return 0; }
inline uint32_t analogReadMilliVolts(uint8_t) { return 0; }
inline void analogReadResolution(uint8_t) {}
inline void analogSetAttenuation(int) {}
inline void attachInterrupt(uint8_t, void (*)(), int) {}
inline void detachInterrupt(uint8_t) {}
inline uint8_t digitalPinToInterrupt(uint8_t p) { return p; }
inline bool setCpuFrequencyMhz(uint32_t) { return true; }
inline uint32_t getCpuFrequencyMhz() { return 240; }
inline long random(long howbig) { return howbig <= 0 ? 0 : ::random() % howbig; }
inline long random(long lo, long hi) { return hi <= lo ? lo : lo + ::random() % (hi - lo); }
inline void randomSeed(unsigned long s) { srandom(s); }
inline long map(long x, long in_min, long in_max, long out_min, long out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
template <typename T, typename L, typename H>
inline T constrain(T v, L lo, H hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define lowByte(w) ((uint8_t)((w) & 0xff))
#define highByte(w) ((uint8_t)((w) >> 8))

#include "Esp.h"
#include "HardwareSerial.h"
#include "Print.h"
#include "Stream.h"
#include "WString.h"

#endif  // __cplusplus
