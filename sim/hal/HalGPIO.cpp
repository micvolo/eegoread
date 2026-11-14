// Host simulator HalGPIO: buttons, Home key and touch fed from the web UI.
// Gesture rules mirror freeink-sdk InputManager (tap slop, swipe threshold,
// long-press timing) so activities see the same edges as on the device.
#include <HalGPIO.h>

#include <cstdlib>

#include "../host/SimHost.h"

HalGPIO gpio;

namespace {
constexpr unsigned long HOME_KEY_LONG_PRESS_MS = 700;
constexpr int TOUCH_TAP_SLOP_PX = 28;
constexpr int TOUCH_SWIPE_MIN_PX = 60;
constexpr int TOUCH_TAP_RELEASE_SLOP_PX = TOUCH_SWIPE_MIN_PX - 1;
constexpr unsigned long TOUCH_SWIPE_MAX_MS = 700;
constexpr unsigned long TOUCH_LONG_PRESS_MS = 500;

struct Point {
  int x = 0, y = 0;
  unsigned long t = 0;
};

struct State {
  // buttons
  uint8_t current = 0;
  uint8_t pressedEvents = 0;
  uint8_t releasedEvents = 0;
  unsigned long pressStart = 0, pressFinish = 0;
  unsigned long powerStart = 0, powerFinish = 0;
  // home key
  bool homeDown = false;
  unsigned long homeDownAt = 0;
  bool homeLongFired = false;
  bool homePressedEv = false, homeTapEv = false, homeLongEv = false;
  // touch
  bool touchPressed = false;
  bool touchPressedEv = false, touchReleasedEv = false, touchLongEv = false;
  bool longFired = false;
  bool movedBeyondTapSlop = false, movedBeyondReleaseSlop = false;
  bool suppressed = false;
  Point down, last;
  unsigned long lastHeldMs = 0;
} s;

void normalize(const Point& p, float& nx, float& ny) {
  const auto& t = BoardConfig::ACTIVE.touch;
  const float w = t.rawMaxX > t.rawMinX ? static_cast<float>(t.rawMaxX - t.rawMinX) : 1.f;
  const float h = t.rawMaxY > t.rawMinY ? static_cast<float>(t.rawMaxY - t.rawMinY) : 1.f;
  auto clamp01 = [](float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); };
  nx = clamp01(p.x / w);
  ny = clamp01(p.y / h);
}

void trackMove(int x, int y) {
  s.last = {x, y, millis()};
  const int dx = std::abs(x - s.down.x), dy = std::abs(y - s.down.y);
  if (dx > TOUCH_TAP_SLOP_PX || dy > TOUCH_TAP_SLOP_PX) s.movedBeyondTapSlop = true;
  if (dx > TOUCH_TAP_RELEASE_SLOP_PX || dy > TOUCH_TAP_RELEASE_SLOP_PX) s.movedBeyondReleaseSlop = true;
}

// Applies one queued event. Returns true if it produced an edge, so update()
// delivers at most one edge per frame like the debounced hardware does.
bool apply(const sim::InputEvent& ev) {
  const unsigned long now = millis();
  using T = sim::InputEvent::Type;
  switch (ev.type) {
    case T::KeyDown:
    case T::KeyUp: {
      const bool down = ev.type == T::KeyDown;
      if (ev.key == sim::Key::Home) {
        if (down && !s.homeDown) {
          s.homeDown = true;
          s.homeDownAt = now;
          s.homeLongFired = false;
          s.homePressedEv = true;
        } else if (!down && s.homeDown) {
          s.homeDown = false;
          if (!s.homeLongFired) s.homeTapEv = true;
        }
        return true;
      }
      const uint8_t mask = static_cast<uint8_t>(1u << static_cast<uint8_t>(ev.key));
      const uint8_t next = down ? (s.current | mask) : (s.current & ~mask);
      if (next == s.current) return false;
      s.pressedEvents = next & ~s.current;
      s.releasedEvents = s.current & ~next;
      if (s.pressedEvents && s.current == 0) s.pressStart = now;
      if (s.releasedEvents && next == 0) s.pressFinish = now;
      if (s.pressedEvents & (1u << HalGPIO::BTN_POWER)) s.powerStart = now;
      if (s.releasedEvents & (1u << HalGPIO::BTN_POWER)) s.powerFinish = now;
      s.current = next;
      return true;
    }
    case T::TouchDown:
      s.touchPressed = true;
      s.touchPressedEv = true;
      s.longFired = false;
      s.movedBeyondTapSlop = s.movedBeyondReleaseSlop = false;
      s.down = s.last = {ev.x, ev.y, now};
      return true;
    case T::TouchMove:
      if (s.touchPressed) trackMove(ev.x, ev.y);
      return false;
    case T::TouchUp:
      if (!s.touchPressed) return false;
      trackMove(ev.x, ev.y);
      s.touchPressed = false;
      s.touchReleasedEv = true;
      s.lastHeldMs = now - s.down.t;
      return true;
  }
  return false;
}
}  // namespace

bool HalGPIO::isXteinkDevice() const { return false; }
bool HalGPIO::hasEdgeSideButtons() const { return false; }

void HalGPIO::begin(bool) { _deviceType = DeviceType::X4; }
void HalGPIO::beginTouch() {}
void HalGPIO::prepareForDeepSleep() {}

void HalGPIO::update() {
  const unsigned long now = millis();
  s.pressedEvents = s.releasedEvents = 0;
  s.homePressedEv = s.homeTapEv = s.homeLongEv = false;
  const bool wasReleaseFrame = s.touchReleasedEv;
  s.touchPressedEv = s.touchReleasedEv = s.touchLongEv = false;
  // The suppression latch clears once the contact is fully over.
  if (wasReleaseFrame && !s.touchPressed) s.suppressed = false;

  sim::InputEvent ev;
  while (sim::popDueInput(now, ev)) {
    if (apply(ev)) break;
  }

  if (s.homeDown && !s.homeLongFired && now - s.homeDownAt >= HOME_KEY_LONG_PRESS_MS) {
    s.homeLongFired = true;
    s.homeLongEv = true;
  }
  if (s.touchPressed && !s.longFired && !s.movedBeyondTapSlop && now - s.down.t >= TOUCH_LONG_PRESS_MS) {
    s.longFired = true;
    s.touchLongEv = true;
  }
  capacitivePagePressed = false;
  usbStateChanged = false;
}

bool HalGPIO::isPressed(uint8_t i) const { return (s.current & (1u << i)) != 0; }
bool HalGPIO::wasPressed(uint8_t i) const { return (s.pressedEvents & (1u << i)) != 0; }
bool HalGPIO::wasAnyPressed() const { return s.pressedEvents != 0; }
bool HalGPIO::wasReleased(uint8_t i) const { return (s.releasedEvents & (1u << i)) != 0; }
bool HalGPIO::wasAnyReleased() const { return s.releasedEvents != 0; }
unsigned long HalGPIO::getHeldTime() const {
  return s.current ? millis() - s.pressStart : s.pressFinish - s.pressStart;
}
unsigned long HalGPIO::getPowerButtonHeldTime() const {
  return isPressed(BTN_POWER) ? millis() - s.powerStart : s.powerFinish - s.powerStart;
}
bool HalGPIO::rawInputActive() { return s.current != 0 || sim::hasPendingInput(); }
bool HalGPIO::hasTouch() const { return true; }
bool HalGPIO::hasHomeKey() const { return BoardConfig::hasHomeKey(); }
bool HalGPIO::hasToggleSwitch() const { return false; }
bool HalGPIO::isToggleSwitchOn() const { return false; }
bool HalGPIO::wasHomeKeyPressed() const { return s.homePressedEv; }
bool HalGPIO::wasHomeKeyTapped() const { return s.homeTapEv; }
bool HalGPIO::wasHomeKeyLongPressed() const { return s.homeLongEv; }

bool HalGPIO::wasTouchTap(float& nx, float& ny) const {
  if (!s.touchReleasedEv || s.suppressed || s.movedBeyondReleaseSlop) return false;
  normalize(s.down, nx, ny);
  return true;
}
bool HalGPIO::wasTouchDown(float& nx, float& ny) const {
  if (!s.touchPressedEv) return false;
  normalize(s.down, nx, ny);
  return true;
}
bool HalGPIO::wasTouchReleased() const { return s.touchReleasedEv && !s.suppressed; }
bool HalGPIO::isTouchTapCandidate(float& nx, float& ny, unsigned long& heldMs) const {
  if (!s.touchPressed || s.movedBeyondTapSlop || s.suppressed) return false;
  normalize(s.down, nx, ny);
  heldMs = millis() - s.down.t;
  return true;
}
bool HalGPIO::isTouchHeldAt(float& nx, float& ny) const {
  if (!s.touchPressed || s.suppressed) return false;
  normalize(s.last, nx, ny);
  return true;
}
bool HalGPIO::wasTouchLongPress(float& nx, float& ny) const {
  if (!s.touchLongEv) return false;
  normalize(s.down, nx, ny);
  return true;
}
void HalGPIO::suppressTouchContact() {
  if (s.touchPressed || s.touchReleasedEv) s.suppressed = true;
}
unsigned long HalGPIO::lastTouchHeldMs() const { return s.lastHeldMs; }
bool HalGPIO::wasSwipe(float& nxs, float& nys, float& nxe, float& nye) const {
  if (!s.touchReleasedEv || s.suppressed) return false;
  if (s.lastHeldMs > TOUCH_SWIPE_MAX_MS) return false;
  const int adx = std::abs(s.last.x - s.down.x), ady = std::abs(s.last.y - s.down.y);
  if (adx < TOUCH_SWIPE_MIN_PX && ady < TOUCH_SWIPE_MIN_PX) return false;
  normalize(s.down, nxs, nys);
  normalize(s.last, nxe, nye);
  return true;
}
bool HalGPIO::wasTouchActivity() const {
  return s.touchPressedEv || s.touchReleasedEv || (!s.touchPressed && (s.homePressedEv || s.homeTapEv || s.homeLongEv));
}
void HalGPIO::setSharedConfirmPowerShortPressEmitsPower(bool) {}
bool HalGPIO::verifyPowerButtonWakeup() { return true; }
bool HalGPIO::isUsbConnected() const { return false; }
bool HalGPIO::coldBootImpliesPowerButton() const { return false; }
bool HalGPIO::wasUsbStateChanged() const { return usbStateChanged; }
HalGPIO::WakeupReason HalGPIO::getWakeupReason() const {
  return sim::wokeFromSleep() ? WakeupReason::PowerButton : WakeupReason::Other;
}
