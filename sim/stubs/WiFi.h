#pragma once
// Host simulator: Wi-Fi radio that is always off and never connects.
#include <Arduino.h>

#include <functional>

#include "IPAddress.h"
#include "WiFiClient.h"
#include "esp_wifi.h"

typedef enum {
  WL_NO_SHIELD = 255,
  WL_IDLE_STATUS = 0,
  WL_NO_SSID_AVAIL,
  WL_SCAN_COMPLETED,
  WL_CONNECTED,
  WL_CONNECT_FAILED,
  WL_CONNECTION_LOST,
  WL_DISCONNECTED
} wl_status_t;
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)
typedef enum { WIFI_SORT_BY_RSSI, WIFI_CONNECT_AP_BY_SIGNAL = 0, WIFI_CONNECT_AP_BY_SECURITY } wifi_sort_method_t;
typedef enum { WIFI_FAST_SCAN, WIFI_ALL_CHANNEL_SCAN } wifi_scan_method_t;
typedef enum {
  ARDUINO_EVENT_WIFI_READY = 0,
  ARDUINO_EVENT_WIFI_STA_START,
  ARDUINO_EVENT_WIFI_STA_STOP,
  ARDUINO_EVENT_WIFI_STA_CONNECTED,
  ARDUINO_EVENT_WIFI_STA_DISCONNECTED,
  ARDUINO_EVENT_WIFI_STA_GOT_IP,
  ARDUINO_EVENT_WIFI_AP_START,
  ARDUINO_EVENT_WIFI_AP_STOP,
  ARDUINO_EVENT_MAX
} arduino_event_id_t;
typedef union {
  int unused;
} arduino_event_info_t;
typedef struct {
  arduino_event_id_t event_id;
  arduino_event_info_t event_info;
} arduino_event_t;
typedef int wifi_event_id_t;
#define WIFI_OFF WIFI_MODE_NULL
#define WIFI_STA WIFI_MODE_STA
#define WIFI_AP WIFI_MODE_AP
#define WIFI_AP_STA WIFI_MODE_APSTA

class WiFiClass {
 public:
  using EventCb = std::function<void(arduino_event_id_t, arduino_event_info_t)>;
  bool mode(wifi_mode_t m) {
    mode_ = m;
    return true;
  }
  wifi_mode_t getMode() const { return mode_; }
  wl_status_t begin(const char*, const char* = nullptr, int32_t = 0, const uint8_t* = nullptr, bool = true) {
    return WL_CONNECT_FAILED;
  }
  wl_status_t status() const { return WL_DISCONNECTED; }
  bool disconnect(bool = false, bool = false) { return true; }
  bool isConnected() const { return false; }
  IPAddress localIP() const { return IPAddress(); }
  IPAddress softAPIP() const { return IPAddress(192, 168, 4, 1); }
  bool softAP(const char*, const char* = nullptr, int = 1, int = 0, int = 4) { return false; }
  bool softAPdisconnect(bool = false) { return true; }
  uint8_t softAPgetStationNum() { return 0; }
  int8_t RSSI(uint8_t = 0) const { return -100; }
  String SSID(uint8_t = 0) const { return String(""); }
  uint8_t* BSSID(uint8_t = 0) { return bssid_; }
  uint8_t* BSSID(uint8_t* out) {
    memset(out, 0, 6);
    return out;
  }
  int32_t channel(uint8_t = 0) { return 0; }
  wifi_auth_mode_t encryptionType(uint8_t = 0) const { return WIFI_AUTH_OPEN; }
  int16_t scanNetworks(bool = false, bool = false, bool = false, uint32_t = 300, uint8_t = 0, const char* = nullptr,
                       const uint8_t* = nullptr) {
    return 0;
  }
  int16_t scanComplete() { return 0; }
  void scanDelete() {}
  bool setSleep(bool) { return true; }
  bool setSleep(wifi_ps_type_t) { return true; }
  bool setHostname(const char*) { return true; }
  const char* getHostname() { return "crosspoint-sim"; }
  bool setAutoReconnect(bool) { return true; }
  void persistent(bool) {}
  void setSortMethod(wifi_sort_method_t) {}
  void setScanMethod(wifi_scan_method_t) {}
  String macAddress() const { return String("AA:BB:CC:DD:EE:FF"); }
  uint8_t* macAddress(uint8_t* mac) const {
    static const uint8_t m[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    memcpy(mac, m, 6);
    return mac;
  }
  wifi_event_id_t onEvent(EventCb, arduino_event_id_t = ARDUINO_EVENT_MAX) { return 0; }
  void removeEvent(wifi_event_id_t) {}

 private:
  wifi_mode_t mode_ = WIFI_MODE_NULL;
  uint8_t bssid_[6] = {0};
};
extern WiFiClass WiFi;
