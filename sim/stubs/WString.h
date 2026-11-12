#pragma once
// Host simulator: Arduino String on std::string.
#ifdef __cplusplus
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <cctype>
#include <string>

class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))

class String {
 public:
  String() = default;
  String(const char* s) : s_(s ? s : "") {}
  String(const char* s, size_t n) : s_(s ? std::string(s, n) : std::string()) {}
  String(const __FlashStringHelper* s) : s_(reinterpret_cast<const char*>(s)) {}
  explicit String(char c) : s_(1, c) {}
  explicit String(int v, unsigned char base = 10) : s_(fmtInt(v, base)) {}
  explicit String(unsigned int v, unsigned char base = 10) : s_(fmtUInt(v, base)) {}
  explicit String(long v, unsigned char base = 10) : s_(fmtInt(v, base)) {}
  explicit String(unsigned long v, unsigned char base = 10) : s_(fmtUInt(v, base)) {}
  explicit String(long long v) : s_(std::to_string(v)) {}
  explicit String(unsigned long long v) : s_(std::to_string(v)) {}
  explicit String(unsigned char v, unsigned char base = 10) : s_(fmtUInt(v, base)) {}
  explicit String(float v, unsigned int decimals = 2) : s_(fmtFloat(v, decimals)) {}
  explicit String(double v, unsigned int decimals = 2) : s_(fmtFloat(v, decimals)) {}

  const char* c_str() const { return s_.c_str(); }
  unsigned int length() const { return static_cast<unsigned int>(s_.size()); }
  bool isEmpty() const { return s_.empty(); }
  bool reserve(unsigned int n) {
    s_.reserve(n);
    return true;
  }
  char charAt(unsigned int i) const { return i < s_.size() ? s_[i] : 0; }
  void setCharAt(unsigned int i, char c) {
    if (i < s_.size()) s_[i] = c;
  }
  char operator[](unsigned int i) const { return charAt(i); }
  char& operator[](unsigned int i) { return s_[i]; }

  String substring(unsigned int from) const { return from >= s_.size() ? String() : fromStd(s_.substr(from)); }
  String substring(unsigned int from, unsigned int to) const {
    if (from > to) std::swap(from, to);
    if (from >= s_.size()) return String();
    return fromStd(s_.substr(from, std::min<size_t>(to, s_.size()) - from));
  }
  int indexOf(char c, unsigned int from = 0) const { return pos(s_.find(c, from)); }
  int indexOf(const String& s, unsigned int from = 0) const { return pos(s_.find(s.s_, from)); }
  int indexOf(const char* s, unsigned int from = 0) const { return pos(s_.find(s, from)); }
  int lastIndexOf(char c) const { return pos(s_.rfind(c)); }
  int lastIndexOf(char c, unsigned int from) const { return pos(s_.rfind(c, from)); }
  int lastIndexOf(const String& s) const { return pos(s_.rfind(s.s_)); }
  int lastIndexOf(const char* s) const { return pos(s_.rfind(s)); }
  bool startsWith(const String& p) const { return s_.compare(0, p.s_.size(), p.s_) == 0; }
  bool startsWith(const String& p, unsigned int off) const {
    return off <= s_.size() && s_.compare(off, p.s_.size(), p.s_) == 0;
  }
  bool endsWith(const String& p) const {
    return s_.size() >= p.s_.size() && s_.compare(s_.size() - p.s_.size(), p.s_.size(), p.s_) == 0;
  }
  bool equals(const String& o) const { return s_ == o.s_; }
  bool equals(const char* o) const { return s_ == (o ? o : ""); }
  bool equalsIgnoreCase(const String& o) const { return strcasecmp(c_str(), o.c_str()) == 0; }
  int compareTo(const String& o) const { return s_.compare(o.s_); }
  void toLowerCase() {
    for (auto& c : s_) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  }
  void toUpperCase() {
    for (auto& c : s_) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
  }
  void trim() {
    size_t b = 0, e = s_.size();
    while (b < e && isspace(static_cast<unsigned char>(s_[b]))) ++b;
    while (e > b && isspace(static_cast<unsigned char>(s_[e - 1]))) --e;
    s_ = s_.substr(b, e - b);
  }
  void replace(char a, char b) { std::replace(s_.begin(), s_.end(), a, b); }
  void replace(const String& a, const String& b) {
    if (a.s_.empty()) return;
    size_t p = 0;
    while ((p = s_.find(a.s_, p)) != std::string::npos) {
      s_.replace(p, a.s_.size(), b.s_);
      p += b.s_.size();
    }
  }
  void remove(unsigned int index) {
    if (index < s_.size()) s_.erase(index);
  }
  void remove(unsigned int index, unsigned int count) {
    if (index < s_.size()) s_.erase(index, count);
  }
  long toInt() const { return strtol(c_str(), nullptr, 10); }
  float toFloat() const { return strtof(c_str(), nullptr); }
  double toDouble() const { return strtod(c_str(), nullptr); }
  void toCharArray(char* buf, unsigned int n, unsigned int index = 0) const { getBytes(buf, n, index); }
  void getBytes(void* buf, unsigned int n, unsigned int index = 0) const {
    if (!n || !buf) return;
    char* out = static_cast<char*>(buf);
    size_t len = index < s_.size() ? std::min<size_t>(n - 1, s_.size() - index) : 0;
    if (len) memcpy(out, s_.data() + index, len);
    out[len] = 0;
  }
  bool concat(const String& o) {
    s_ += o.s_;
    return true;
  }
  bool concat(const char* o) {
    if (o) s_ += o;
    return true;
  }
  bool concat(const char* o, unsigned int n) {
    if (o) s_.append(o, n);
    return true;
  }
  bool concat(char c) {
    s_ += c;
    return true;
  }
  bool concat(int v) { return concat(String(v)); }
  bool concat(unsigned int v) { return concat(String(v)); }
  bool concat(long v) { return concat(String(v)); }
  bool concat(unsigned long v) { return concat(String(v)); }

  String& operator+=(const String& o) {
    s_ += o.s_;
    return *this;
  }
  String& operator+=(const char* o) {
    if (o) s_ += o;
    return *this;
  }
  String& operator+=(const std::string& o) {
    s_ += o;
    return *this;
  }
  String& operator+=(char c) {
    s_ += c;
    return *this;
  }
  String& operator+=(int v) { return *this += String(v); }
  String& operator+=(unsigned int v) { return *this += String(v); }
  String& operator+=(long v) { return *this += String(v); }
  String& operator+=(unsigned long v) { return *this += String(v); }
  String& operator+=(long long v) { return *this += String(v); }
  String& operator+=(unsigned long long v) { return *this += String(v); }
  String& operator+=(uint8_t v) { return *this += String(static_cast<unsigned int>(v)); }
  String& operator+=(float v) { return *this += String(v); }
  String& operator+=(double v) { return *this += String(v); }

  bool operator==(const String& o) const { return s_ == o.s_; }
  bool operator==(const char* o) const { return s_ == (o ? o : ""); }
  bool operator!=(const String& o) const { return s_ != o.s_; }
  bool operator!=(const char* o) const { return !(*this == o); }
  bool operator<(const String& o) const { return s_ < o.s_; }
  bool operator>(const String& o) const { return s_ > o.s_; }
  explicit operator bool() const { return true; }

  // Used by ArduinoJson's Arduino String adapter and by code that writes in place.
  const std::string& str() const { return s_; }
  std::string& str() { return s_; }
  char* begin() { return s_.data(); }
  char* end() { return s_.data() + s_.size(); }
  const char* begin() const { return s_.data(); }
  const char* end() const { return s_.data() + s_.size(); }

 private:
  static String fromStd(const std::string& v) { return String(v.c_str(), v.size()); }
  static int pos(size_t p) { return p == std::string::npos ? -1 : static_cast<int>(p); }
  static std::string fmtUInt(unsigned long long v, unsigned base) {
    if (base == 10) return std::to_string(v);
    if (v == 0) return "0";
    std::string r;
    while (v) {
      int d = static_cast<int>(v % base);
      r.insert(r.begin(), static_cast<char>(d < 10 ? '0' + d : 'a' + d - 10));
      v /= base;
    }
    return r;
  }
  static std::string fmtInt(long long v, unsigned base) {
    if (base == 10) return std::to_string(v);
    return fmtUInt(static_cast<unsigned long long>(v), base);
  }
  static std::string fmtFloat(double v, unsigned decimals) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%.*f", static_cast<int>(decimals), v);
    return buf;
  }
  std::string s_;
};

inline String operator+(const String& a, const String& b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, const char* b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const char* a, const String& b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, char b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, int b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, unsigned int b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, long b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, unsigned long b) {
  String r(a);
  r += b;
  return r;
}
inline String operator+(const String& a, const std::string& b) {
  String r(a);
  r += b;
  return r;
}
inline bool operator==(const char* a, const String& b) { return b == a; }

typedef String StringSumHelper;
#endif
