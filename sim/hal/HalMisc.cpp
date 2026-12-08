// Host simulator: clock, frontlight, power, system and tilt HALs.
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <Logging.h>

#include <ctime>
#include <string>

#include "../host/SimHost.h"

// ---- clock: host wall time, as if the RTC were set -------------------------
HalClock halClock;
void HalClock::begin() { _available = true; }
void HalClock::setTimezone(const char* posixTz) {
  setenv("TZ", posixTz && posixTz[0] != '\0' ? posixTz : "UTC0", 1);
  tzset();
}
bool HalClock::localTime(struct tm& out) const {
  const time_t now = time(nullptr);
  localtime_r(&now, &out);
  return true;
}
bool HalClock::getTime(uint8_t& hour, uint8_t& minute) const {
  struct tm t;
  localTime(t);
  hour = static_cast<uint8_t>(t.tm_hour);
  minute = static_cast<uint8_t>(t.tm_min);
  return true;
}
bool HalClock::formatTime(char* buf, size_t bufSize, bool use12Hour) const {
  if (bufSize < (use12Hour ? 9u : 6u)) return false;
  struct tm t;
  localTime(t);
  if (use12Hour) {
    int h = t.tm_hour % 12;
    if (h == 0) h = 12;
    snprintf(buf, bufSize, "%d:%02d %s", h, t.tm_min, t.tm_hour >= 12 ? "PM" : "AM");
  } else {
    snprintf(buf, bufSize, "%02d:%02d", t.tm_hour, t.tm_min);
  }
  return true;
}

// ---- frontlight ------------------------------------------------------------
// A lit unit with warm/cool LEDs, so the light panel can be laid out.
HalFrontlight HalFrontlight::instance;
bool HalFrontlight::present() const { return true; }
bool HalFrontlight::hasColorTemperature() const { return true; }
void HalFrontlight::begin(uint8_t brightness, uint8_t warmth, bool on) {
  lastBrightness = brightness;
  lastWarmth = warmth;
  lit = on;
}
void HalFrontlight::setBrightness(uint8_t percent) { lastBrightness = percent; }
void HalFrontlight::setWarmth(uint8_t warmPercent) { lastWarmth = warmPercent; }
void HalFrontlight::setOn(bool on) { lit = on; }

// ---- power -----------------------------------------------------------------
HalPowerManager powerManager;
void HalPowerManager::begin() { modeMutex = xSemaphoreCreateMutex(); }
void HalPowerManager::setPowerSaving(bool enabled) { isLowPower = enabled; }
void HalPowerManager::startDeepSleep(HalGPIO&, bool) const {
  LOG_INF("SIM", "Deep sleep: press Power to wake");
  sim::deepSleepUntilPower();
}
uint16_t HalPowerManager::getBatteryPercentage() const { return 87; }
HalPowerManager::Lock::Lock() {}
HalPowerManager::Lock::~Lock() {}

// ---- system ----------------------------------------------------------------
namespace HalSystem {
void begin() {}
void checkPanic() {}
void clearPanic() {}
std::string getPanicInfo(bool) { return "Eegoread version: " EEGOREAD_VERSION "\n\n(simulator: no panic data)"; }
bool isRebootFromPanic() { return false; }
}  // namespace HalSystem

// ---- tilt: no IMU ----------------------------------------------------------
HalTiltSensor halTiltSensor;
bool HalTiltSensor::readGyro(float&, float&, float&) const { return false; }
void HalTiltSensor::begin() { _available = false; }
bool HalTiltSensor::wake() { return false; }
bool HalTiltSensor::deepSleep() { return false; }
void HalTiltSensor::update(uint8_t, uint8_t, bool) {}
bool HalTiltSensor::wasTiltedForward() { return false; }
bool HalTiltSensor::wasTiltedBack() { return false; }
bool HalTiltSensor::hadActivity() { return false; }
void HalTiltSensor::clearPendingEvents() {}
