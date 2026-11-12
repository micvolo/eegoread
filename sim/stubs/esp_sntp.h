#pragma once
#include <sys/time.h>
typedef enum { SNTP_SYNC_STATUS_RESET, SNTP_SYNC_STATUS_COMPLETED, SNTP_SYNC_STATUS_IN_PROGRESS } sntp_sync_status_t;
typedef void (*sntp_sync_time_cb_t)(struct timeval* tv);
static inline sntp_sync_status_t sntp_get_sync_status(void) { return SNTP_SYNC_STATUS_RESET; }
static inline void sntp_set_time_sync_notification_cb(sntp_sync_time_cb_t) {}
static inline int sntp_enabled(void) { return 0; }
static inline int esp_sntp_enabled(void) { return 0; }
static inline void sntp_stop(void) {}
static inline void esp_sntp_stop(void) {}
static inline void configTzTime(const char* tz, const char*, const char* = nullptr, const char* = nullptr) {
  setenv("TZ", tz, 1);
  tzset();
}
static inline void configTime(long, int, const char*, const char* = nullptr, const char* = nullptr) {}
