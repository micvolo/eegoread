#include <BoardConfig.h>

using namespace BoardConfig;
static_assert(EEGO_A4.displayWidth == 768 && EEGO_A4.displayHeight == 552);
static_assert(MAX_FRAMEBUFFER_BYTES == 52992);
static_assert(EEGO_A4.displayController == DisplayController::UC8279C);
static_assert(EEGO_A4.display.sclk == 42 && EEGO_A4.display.mosi == 45 &&
              EEGO_A4.display.cs == 21 && EEGO_A4.display.dc == 14 &&
              EEGO_A4.display.rst == 13 && EEGO_A4.display.busy == 41 &&
              EEGO_A4.display.powerEnable == 6 && EEGO_A4.displaySpiHz == 20000000);
static_assert(EEGO_A4.sd.sclk == 39 && EEGO_A4.sd.miso == 40 &&
              EEGO_A4.sd.mosi == 38 && EEGO_A4.sd.cs == 47 &&
              EEGO_A4.sd.powerEnable == -1 && EEGO_A4.sd.separateSpi &&
              EEGO_A4.sd.spiHz == 20000000 && EEGO_A4.sdmmc.busWidth == 0);
static_assert(EEGO_A4.input.up == 5 && EEGO_A4.input.down == 7 &&
              EEGO_A4.input.power == 8 && EEGO_A4.input.powerActiveHigh);
static_assert(EEGO_A4.power.latch0 == 4 && EEGO_A4.power.latch1 == -1);
static_assert(EEGO_A4.touch.controller == TouchController::Gslx680 &&
              EEGO_A4.touch.sda == 2 && EEGO_A4.touch.scl == 1 &&
              EEGO_A4.touch.reset == 3 && EEGO_A4.touch.i2cAddress == 0x40 &&
              EEGO_A4.touch.hasHomeKey);
static_assert(EEGO_A4.batteryAdc == 10 && EEGO_A4.batteryChargeStatus == 11 &&
              EEGO_A4.batteryChargeStatusActiveHigh &&
              EEGO_A4.batteryGauge.gaugeType == GaugeType::Cw2015 &&
              EEGO_A4.batteryGauge.gaugeAddr == 0x62);
static_assert(EEGO_A4.sensors.rtcType == RtcType::Pcf8563 && EEGO_A4.sensors.rtcAddr == 0x51);
static_assert(EEGO_A4.i2cFrontlight.controller == I2cFrontlightController::Lm3630a &&
              EEGO_A4.i2cFrontlight.address == 0x36 && EEGO_A4.i2cFrontlight.enable == 12);
static_assert(EEGO_A4.uiScale == 1.2f && EEGO_A4.wifiMaxTxPower == 60);
static_assert(EEGO_A4.viewableInsets.top == 24 && EEGO_A4.viewableInsets.right == 8 &&
              EEGO_A4.viewableInsets.bottom == 16 && EEGO_A4.viewableInsets.left == 8);
static_assert(EEGO_A4.headerOffsetY == 6 && EEGO_A4.cornerRadius == 24 &&
              EEGO_A4.tabBarOffsetY == 18 && EEGO_A4.tabBarHeightPct == 80 &&
              EEGO_A4.tabBarWidthPct == 80 && EEGO_A4.statusBarOffsetY == 6 &&
              EEGO_A4.bottomCornerRadius == 40);
int main() {}
