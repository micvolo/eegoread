#pragma once

// Eegoread's bundled SDK targets EEGO A4 only. Firmware and simulator share
// this pin map; optional A4 peripherals are probed at runtime.
#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_rom_sys.h>

#if !FREEINK_DEVICE_EEGO_A4
#error "This SDK targets EEGO A4. Build the eego_a4 environment."
#endif
#if FREEINK_DEVICE_X4 || FREEINK_DEVICE_X3 || FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || \
    FREEINK_DEVICE_M5 || FREEINK_DEVICE_MURPHY || FREEINK_DEVICE_DELINK || FREEINK_DEVICE_LILYGO || \
    FREEINK_DEVICE_M5PAPER || FREEINK_DEVICE_STICKY || FREEINK_DEVICE_PAPERMONO || FREEINK_DEVICE_PAPERS3 || \
    FREEINK_DEVICE_MURPHY_M4 || FREEINK_DEVICE_ONEPAGE || FREEINK_DEVICE_WS397 || \
    FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_PICCO
#error "Other device profiles are not bundled in Eegoread."
#endif

// Shared SDK interfaces retain compatibility flags, not other board profiles.
#define FREEINK_MCU_C3 0
#define FREEINK_MCU_C61 0
#define FREEINK_MCU_S3 1
#define FREEINK_MCU_ESP32 0
#define FREEINK_DRIVER_SSD1677 0
#define FREEINK_DRIVER_UC8253_X3 0
#define FREEINK_DRIVER_UC8279 0
#define FREEINK_DRIVER_UC8179 0
#define FREEINK_DRIVER_UC8279_X4 0
#define FREEINK_DRIVER_ED2208 0
#define FREEINK_DRIVER_M5_OFFICIAL 0
#define FREEINK_DRIVER_UC8253_MURPHY 0
#define FREEINK_DRIVER_LGFX_EPD 0
#define FREEINK_DRIVER_IT8951 0
#define FREEINK_DRIVER_PAPER_MONO 0
#define FREEINK_DRIVER_UC8279C 1
#define FREEINK_CAP_TOUCH 1
#define FREEINK_TOUCH_CHSC6X 0
#define FREEINK_TOUCH_GT911 0
#define FREEINK_TOUCH_FT5X06 0
#define FREEINK_TOUCH_FT6336U 0
#define FREEINK_TOUCH_GSLX680 1
#define FREEINK_TOUCH_CST816S 0
#define FREEINK_TOUCH_TMA525C 0
#define FREEINK_GT911_INT_WAKE 0
#define FREEINK_CAP_FRONTLIGHT 1
#define FREEINK_CAP_WARMLIGHT 1
#define FREEINK_BATTERY_I2C_GAUGE 1
#define FREEINK_CAP_COLOR 0
#define FREEINK_CAP_AUDIO 0
#define FREEINK_CAP_MIC 0
#define FREEINK_CAP_RTC 1
#define FREEINK_CAP_TEMP_HUMIDITY 0
#define FREEINK_CAP_IMU 0
#define FREEINK_CAP_HAPTIC 0
#define FREEINK_CAP_BUZZER 0
#define FREEINK_CAP_LED 0
#define FREEINK_FB_PSRAM 0
#define FREEINK_SD_SDMMC 0
#ifndef FREEINK_CAP_USB_MSC
#define FREEINK_CAP_USB_MSC 0
#endif
#ifndef FREEINK_CAP_BLE_HID_HOST
#define FREEINK_CAP_BLE_HID_HOST 0
#endif
#ifndef FREEINK_CAP_BLE_KEYBOARD
#define FREEINK_CAP_BLE_KEYBOARD FREEINK_CAP_BLE_HID_HOST
#endif
#ifndef FREEINK_BLE_HID_SHOW_UNNAMED_DEVICES
#define FREEINK_BLE_HID_SHOW_UNNAMED_DEVICES 0
#endif
#ifndef FREEINK_BLE_HID_REQUIRE_MITM
#define FREEINK_BLE_HID_REQUIRE_MITM 0
#endif
#ifndef FREEINK_CAP_NET_TLS13
#if defined(FREEINK_NET_WOLFSSL)
#define FREEINK_CAP_NET_TLS13 1
#else
#define FREEINK_CAP_NET_TLS13 0
#endif
#endif
#define FREEINK_LOG_TRANSPORT_SERIAL 0
#define FREEINK_LOG_TRANSPORT_USB_CDC_WRITE 1
#define FREEINK_LOG_TRANSPORT_ROM_PRINTF 2
#ifndef FREEINK_LOG_TRANSPORT
#define FREEINK_LOG_TRANSPORT FREEINK_LOG_TRANSPORT_SERIAL
#endif
#define FREEINK_SERIAL_HAS_TX_TIMEOUT (ARDUINO_USB_CDC_ON_BOOT)

namespace BoardConfig {

inline auto& serialTransport() { return Serial; }
enum class Board : uint8_t { EegoA4 = 14 };
// Enum vocabulary is retained for shared interfaces, not device selection.
enum class InputStyle : uint8_t {
  XteinkAdcLadder, DigitalButtons, DigitalConfirmBackHold,
  DigitalConfirmPowerHold, DigitalFiveKey, DigitalTwoButton, OnePageAdcLadder
};
enum class DisplayController : uint8_t {
  SSD1677 = 0, UC8253 = 2, ED2208 = 3, LgfxEpd = 4, IT8951 = 5,
  UC8279 = 6, UC8179 = 7, UC8279C = 8
};
enum class TouchController : uint8_t { None, Chsc6x, Gt911, Ft5x06, Ft6336u, Gslx680, Cst816s, Tma525c };
enum class AudioOutput : uint8_t { None, I2sDac, I2sEs8388, I2sEs8311, PwmBuzzer, MetalioModule };
enum class LedColorOrder : uint8_t { RGB, GRB };
enum class GaugeType : uint8_t { Bq27220, Cw2017, Axp2101, Cw2015 };
enum class ChargerType : uint8_t { Bq25896, Sgm41562 };
enum class I2cFrontlightController : uint8_t { None, Lm3630a, PiccoDualLed };
enum class MicInput : uint8_t { None, Pdm, MetalioModule };
enum class RtcType : uint8_t { None, Pcf8563, Ds3231, Rx8130, Pcf85063 };
enum class ImuType : uint8_t { None, Lsm6ds3, Qmi8658, Sc7a20h, Bmi270 };
constexpr int8_t PIN_UNASSIGNED = -1;

struct DisplayPins { int8_t sclk, mosi, cs, dc, rst, busy, powerEnable; };
struct SdPins {
  int8_t sclk, miso, mosi, cs, powerEnable;
  bool separateSpi;
  uint32_t spiHz;
  bool powerActiveHigh = true;
  bool powerCycleOnMount = true;
};
struct SdmmcPins {
  int8_t clk, cmd, d0, d1, d2, d3;
  uint8_t busWidth;
};
struct BatteryGaugeConfig {
  int8_t i2cSda, i2cScl;
  uint32_t i2cHz;
  uint8_t gaugeAddr, chargerAddr;
  uint8_t i2cBus = 0;
  GaugeType gaugeType = GaugeType::Bq27220;
  uint16_t designCapacityMah = 0;
  ChargerType chargerType = ChargerType::Bq25896;
};
struct InputPins {
  int8_t back, confirm, left, right, up, down, power;
  bool powerActiveHigh;
  int8_t adcLadderPin = PIN_UNASSIGNED;
  int8_t toggleSwitch = PIN_UNASSIGNED;
};
struct TouchConfig {
  TouchController controller;
  int8_t sda, scl, irq, reset;
  uint8_t i2cAddress;
  uint16_t rawMinX, rawMaxX, rawMinY, rawMaxY;
  bool synthesizeConfirm;
  uint8_t i2cAddressAlt;
  bool irqActiveLow;
  bool gt911CoordsAtByte0;
  int8_t powerEnable = PIN_UNASSIGNED;
  bool swapXY = false;
  bool flipX = false;
  bool flipY = false;
  bool hasHomeKey = false;
  bool powerEnableActiveHigh = true;
};
struct FrontlightConfig {
  int8_t gpio;
  uint32_t pwmFrequency;
  uint8_t pwmResolutionBits;
  bool activeHigh;
  int8_t gpioWarm = PIN_UNASSIGNED;
  bool viaPm1Pwm = false;
  uint16_t minStartPermille = 0;
  uint16_t minHoldPermille = 0;
};
struct I2cFrontlightConfig {
  I2cFrontlightController controller;
  int8_t sda, scl;
  uint32_t i2cHz;
  uint8_t address;
  int8_t enable;
};
constexpr I2cFrontlightConfig NO_I2C_FRONTLIGHT = {
    I2cFrontlightController::None, PIN_UNASSIGNED, PIN_UNASSIGNED, 0, 0, PIN_UNASSIGNED};
struct AudioConfig {
  AudioOutput output;
  int8_t bclk, lrclk, dout, mclk, enable;
  bool enableActiveHigh;
  int8_t ampEnable, codecSda, codecScl;
  uint8_t codecAddr;
  int8_t buzzer;
};
struct LedConfig {
  int8_t data;
  uint8_t count;
  LedColorOrder colorOrder;
  bool pmicRgbPower;
  bool paperMonoDiscrete = false;
};
struct MicConfig {
  MicInput input;
  int8_t clk, data, enable;
  bool enableActiveHigh;
};
struct SensorsConfig {
  int8_t i2cSda, i2cScl;
  uint32_t i2cHz;
  uint8_t rtcAddr, tempHumidityAddr, imuAddr;
  uint8_t i2cBus = 0;
  RtcType rtcType = RtcType::None;
  ImuType imuType = ImuType::None;
  bool imuSwapXY = false;
  bool imuFlipX = false;
  bool imuFlipY = false;
};
struct DisplayOrientation { bool mirrorX, mirrorY; };
struct PowerConfig {
  int8_t latch0 = PIN_UNASSIGNED;
  int8_t latch1 = PIN_UNASSIGNED;
  int8_t chargeEnable = PIN_UNASSIGNED;
  bool chargeEnableActiveHigh = false;
};
struct ViewableInsets {
  uint8_t top = 9;
  uint8_t right = 3;
  uint8_t bottom = 3;
  uint8_t left = 3;
};
struct HapticConfig {
  int8_t gpio = PIN_UNASSIGNED;
  bool activeHigh = true;
  uint32_t pwmFrequency = 20000;
};
struct BoardProfile {
  Board board;
  const char* name;
  InputStyle inputStyle;
  DisplayController displayController;
  uint16_t displayWidth, displayHeight;
  DisplayPins display;
  uint32_t displaySpiHz;
  SdPins sd;
  InputPins input;
  int8_t batteryAdc, batteryChargeStatus;
  float batteryDividerMultiplier;
  int8_t usbDetect;
  TouchConfig touch;
  FrontlightConfig frontlight;
  AudioConfig audio;
  LedConfig leds;
  DisplayOrientation orientation;
  SdmmcPins sdmmc;
  BatteryGaugeConfig batteryGauge;
  MicConfig mic = {MicInput::None, PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED, true};
  SensorsConfig sensors = {PIN_UNASSIGNED, PIN_UNASSIGNED, 0, 0, 0, 0, 0, RtcType::None, ImuType::None};
  float uiScale = 1.0f;
  PowerConfig power = {};
  uint8_t displayControllerVariant = 0;
  ViewableInsets viewableInsets = {};
  bool batteryChargeStatusActiveHigh = false;
  I2cFrontlightConfig i2cFrontlight = NO_I2C_FRONTLIGHT;
  HapticConfig haptic = {};
  int8_t headerOffsetY = 0;
  uint8_t cornerRadius = 0;
  int8_t tabBarOffsetY = 0;
  uint8_t tabBarHeightPct = 100;
  uint8_t tabBarWidthPct = 100;
  uint8_t wifiMaxTxPower = 0;
  bool usbDetectActiveHigh = true;
  int8_t statusBarOffsetY = 0;
  uint8_t bottomCornerRadius = 0;
};

constexpr FrontlightConfig NO_FRONTLIGHT = {PIN_UNASSIGNED, 0, 0, true};
constexpr AudioConfig NO_AUDIO = {
    AudioOutput::None, PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED,
    PIN_UNASSIGNED, PIN_UNASSIGNED, true, PIN_UNASSIGNED, PIN_UNASSIGNED,
    PIN_UNASSIGNED, 0, PIN_UNASSIGNED};
constexpr LedConfig NO_LEDS = {PIN_UNASSIGNED, 0, LedColorOrder::GRB, false};
constexpr DisplayOrientation NO_FLIP = {false, false};
constexpr SdmmcPins NO_SDMMC = {
    PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED,
    PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED, 0};
constexpr MicConfig NO_MIC = {
    MicInput::None, PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED, true};

// Pin map and calibration recovered from stock A4 firmware.
constexpr BoardProfile EEGO_A4 = {
    Board::EegoA4,
    "eego_a4",
    InputStyle::DigitalButtons,
    DisplayController::UC8279C,
    768,
    552,
    // GPIO6 is display enable on ADC-battery units. SDCardManager reassigns
    // it to active-low SD power when the optional CW2015 gauge answers.
    {42, 45, 21, 14, 13, 41, 6},
    20000000,
    {39, 40, 38, 47, PIN_UNASSIGNED, true, 20000000},
    // Power is active-HIGH and needs INPUT_PULLDOWN, not INPUT_PULLUP.
    {PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED, PIN_UNASSIGNED, 5, 7, 8, true},
    10,
    11,
    1.559f,
    PIN_UNASSIGNED,
    // GSLX680 factory calibration returns panel-native coordinates.
    {TouchController::Gslx680, 2, 1, PIN_UNASSIGNED, 3, 0x40, 0, 767, 0, 551, false, 0, false, false,
     PIN_UNASSIGNED, false, false, false, true, true},
    NO_FRONTLIGHT,
    NO_AUDIO,
    NO_LEDS,
    NO_FLIP,
    NO_SDMMC,
    // Probe CW2015; fall back to GPIO10 ADC when absent.
    {2, 1, 400000, 0x62, 0, 0, GaugeType::Cw2015},
    NO_MIC,
    {2, 1, 400000, 0x51, 0, 0, 0, RtcType::Pcf8563, ImuType::None},
    1.2f,
    {4},  // power latch
    0,
    {24, 8, 16, 8},
    true,  // charger STAT GPIO11 is HIGH while charging
    // Optional LM3630A frontlight, probed at runtime.
    {I2cFrontlightController::Lm3630a, 2, 1, 400000, 0x36, 12},
    {},
    6,
    24,
    18,
    80,
    80,
    60,  // WiFi ceiling: 15 dBm
    true,
    6,
    40};

constexpr BoardProfile DEFAULT_DEVICE = EEGO_A4;
constexpr uint32_t MAX_FRAMEBUFFER_BYTES = 52992;
static_assert(EEGO_A4.displayWidth / 8 * EEGO_A4.displayHeight == MAX_FRAMEBUFFER_BYTES);
inline BoardProfile ACTIVE = DEFAULT_DEVICE;

// Compatibility queries for shared consumers; they cannot select another board.
inline constexpr bool isM5StackPaperColor() { return false; }
inline constexpr bool isMurphyM3() { return false; }
inline constexpr bool isDeLink() { return false; }
inline constexpr bool isM5PaperV11() { return false; }
inline constexpr bool isM5PaperS3() { return false; }
inline constexpr bool isSticky() { return false; }
inline constexpr bool isX4Pro() { return false; }
inline constexpr bool isX4Classic() { return false; }
inline constexpr bool isPaperMono() { return false; }
inline constexpr bool isEegoA4() { return true; }
inline constexpr bool isMetalioEInk4() { return false; }
inline constexpr bool isOnePage() { return false; }
inline constexpr bool isWsEpaper397() { return false; }
inline constexpr bool isPicco() { return false; }
inline bool hasTouch() { return ACTIVE.touch.controller != TouchController::None; }
inline bool hasHomeKey() { return ACTIVE.touch.hasHomeKey; }
inline bool hasPwmFrontlight() { return ACTIVE.frontlight.gpio != PIN_UNASSIGNED || ACTIVE.frontlight.viaPm1Pwm; }
inline bool hasI2cFrontlight() { return ACTIVE.i2cFrontlight.controller != I2cFrontlightController::None; }
inline bool hasColorTemperatureFrontlight() {
  return ACTIVE.i2cFrontlight.controller == I2cFrontlightController::Lm3630a;
}
inline bool hasAudio() { return ACTIVE.audio.output != AudioOutput::None; }
inline bool hasMic() { return ACTIVE.mic.input != MicInput::None; }
inline bool hasHaptics() { return ACTIVE.haptic.gpio != PIN_UNASSIGNED; }
inline bool hasBuzzer() { return ACTIVE.audio.buzzer != PIN_UNASSIGNED; }
inline bool hasRtc() { return ACTIVE.sensors.rtcAddr != 0; }
inline bool hasTempHumidity() { return ACTIVE.sensors.tempHumidityAddr != 0; }
inline bool hasImu() { return ACTIVE.sensors.imuAddr != 0; }
inline bool hasLeds() { return ACTIVE.leds.data != PIN_UNASSIGNED && ACTIVE.leds.count > 0; }

inline bool latchConflictsWithBus(int8_t pin) {
  if (pin < 0) return false;
  const auto& d = ACTIVE.display;
  return pin == d.sclk || pin == d.mosi || pin == d.cs || pin == d.dc || pin == d.rst || pin == d.busy;
}

inline void holdPowerRails() {
  for (const int8_t pin : {ACTIVE.power.latch0, ACTIVE.power.latch1}) {
    if (pin < 0 || latchConflictsWithBus(pin)) continue;
    // The LOW hold from a previous power-off survives reset and USB wake.
    gpio_hold_dis(static_cast<gpio_num_t>(pin));
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
}

inline void releaseSdRail() {
  if (ACTIVE.sd.powerEnable >= 0) {
    gpio_hold_dis(static_cast<gpio_num_t>(ACTIVE.sd.powerEnable));
    pinMode(ACTIVE.sd.powerEnable, OUTPUT);
    digitalWrite(ACTIVE.sd.powerEnable, ACTIVE.sd.powerActiveHigh ? HIGH : LOW);
  }
  if (ACTIVE.sd.cs >= 0) {
    pinMode(ACTIVE.sd.cs, OUTPUT);
    digitalWrite(ACTIVE.sd.cs, HIGH);
  }
}

}  // namespace BoardConfig
