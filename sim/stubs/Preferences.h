#pragma once
// Host simulator: Preferences persisted under <sdcard>/../nvs/<namespace>/<key>.
#include <Arduino.h>

#include <string>
class Preferences {
 public:
  bool begin(const char* name, bool readOnly = false, const char* = nullptr);
  void end() {}
  bool clear();
  bool remove(const char* key);
  bool isKey(const char* key);
  size_t putBytes(const char* key, const void* value, size_t len);
  size_t getBytes(const char* key, void* buf, size_t maxLen);
  size_t getBytesLength(const char* key);
  size_t putUChar(const char* k, uint8_t v) { return putBytes(k, &v, sizeof(v)); }
  uint8_t getUChar(const char* k, uint8_t d = 0) { return get(k, d); }
  size_t putBool(const char* k, bool v) { return putUChar(k, v ? 1 : 0); }
  bool getBool(const char* k, bool d = false) { return getUChar(k, d ? 1 : 0) != 0; }
  size_t putUShort(const char* k, uint16_t v) { return putBytes(k, &v, sizeof(v)); }
  uint16_t getUShort(const char* k, uint16_t d = 0) { return get(k, d); }
  size_t putShort(const char* k, int16_t v) { return putBytes(k, &v, sizeof(v)); }
  int16_t getShort(const char* k, int16_t d = 0) { return get(k, d); }
  size_t putInt(const char* k, int32_t v) { return putBytes(k, &v, sizeof(v)); }
  int32_t getInt(const char* k, int32_t d = 0) { return get(k, d); }
  size_t putUInt(const char* k, uint32_t v) { return putBytes(k, &v, sizeof(v)); }
  uint32_t getUInt(const char* k, uint32_t d = 0) { return get(k, d); }
  size_t putLong(const char* k, int32_t v) { return putInt(k, v); }
  int32_t getLong(const char* k, int32_t d = 0) { return getInt(k, d); }
  size_t putULong(const char* k, uint32_t v) { return putUInt(k, v); }
  uint32_t getULong(const char* k, uint32_t d = 0) { return getUInt(k, d); }
  size_t putLong64(const char* k, int64_t v) { return putBytes(k, &v, sizeof(v)); }
  int64_t getLong64(const char* k, int64_t d = 0) { return get(k, d); }
  size_t putULong64(const char* k, uint64_t v) { return putBytes(k, &v, sizeof(v)); }
  uint64_t getULong64(const char* k, uint64_t d = 0) { return get(k, d); }
  size_t putFloat(const char* k, float v) { return putBytes(k, &v, sizeof(v)); }
  float getFloat(const char* k, float d = 0) { return get(k, d); }
  size_t putString(const char* k, const char* v) { return putBytes(k, v, strlen(v)); }
  size_t putString(const char* k, const String& v) { return putBytes(k, v.c_str(), v.length()); }
  String getString(const char* k, const String& d = String());
  size_t getString(const char* k, char* buf, size_t maxLen);

 private:
  template <typename T>
  T get(const char* k, T d) {
    T v;
    return getBytes(k, &v, sizeof(v)) == sizeof(v) ? v : d;
  }
  std::string dir_;
  bool readOnly_ = false;
};
