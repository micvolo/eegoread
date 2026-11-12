// Host simulator HalDisplay: a RAM framebuffer published as an image on refresh.
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalGPIO.h>

#include <cstring>
#include <mutex>
#include <vector>

#include "../host/SimHost.h"

HalDisplay display;
extern GfxRenderer renderer;  // src/main.cpp

namespace freeink {
FreeInkDisplay::FreeInkDisplay(int8_t, int8_t, int8_t, int8_t, int8_t, int8_t) : frameBuffer(nullptr) {}
}  // namespace freeink

namespace {
constexpr uint16_t W = BoardConfig::EEGO_A4.displayWidth;
constexpr uint16_t H = BoardConfig::EEGO_A4.displayHeight;
constexpr uint16_t WB = W / 8;
constexpr uint32_t SIZE = static_cast<uint32_t>(WB) * H;

std::vector<uint8_t> fb(SIZE, 0xFF);
std::vector<uint8_t> lsbPlane(SIZE, 0x00);
std::vector<uint8_t> msbPlane(SIZE, 0x00);
std::vector<uint8_t> grayBase(SIZE, 0xFF);  // B/W base frame for the gray overlay
bool lent = false;
bool inverted = false;
freeink::GrayscaleMode grayMode = freeink::GrayscaleMode::Overlay;

// Clockwise quarter turns that show the panel image upright for the reader.
int viewTurns() {
  switch (renderer.getOrientation()) {
    case GfxRenderer::LandscapeCounterClockwise:
      return 0;  // panel-native
    case GfxRenderer::Portrait:
      return 1;
    case GfxRenderer::LandscapeClockwise:
      return 2;
    case GfxRenderer::PortraitInverted:
      return 3;
  }
  return 1;
}

inline bool bit(const std::vector<uint8_t>& plane, uint32_t x, uint32_t y) {
  return (plane[y * WB + (x >> 3)] & (0x80 >> (x & 7))) != 0;
}

void publishBw(const char* reason) {
  std::vector<uint8_t> gray(static_cast<size_t>(W) * H);
  for (uint32_t y = 0; y < H; ++y)
    for (uint32_t x = 0; x < W; ++x) {
      const bool white = bit(fb, x, y);
      gray[y * W + x] = (white != inverted) ? 255 : 0;
    }
  sim::publishFrame(gray, W, H, reason, viewTurns());
}

// UC8279C on the EEGO combines the base with the gray planes (Combined base).
// Overlay masks (LSB,MSB): dark = 11, light = 01; black/white come from the base.
// Absolute planes (LSB,MSB): black = 00, dark = 10, light = 01, white = 11.
void publishGray() {
  std::vector<uint8_t> gray(static_cast<size_t>(W) * H);
  const bool absolute = grayMode != freeink::GrayscaleMode::Overlay;
  for (uint32_t y = 0; y < H; ++y)
    for (uint32_t x = 0; x < W; ++x) {
      const bool l = bit(lsbPlane, x, y);
      const bool m = bit(msbPlane, x, y);
      uint8_t v;
      if (absolute) {
        v = (!l && !m) ? 0 : (l && !m) ? 0x55 : (!l && m) ? 0xAA : 255;
      } else if (l && m) {
        v = 0x55;
      } else if (!l && m) {
        v = 0xAA;
      } else {
        v = bit(grayBase, x, y) ? 255 : 0;
      }
      gray[y * W + x] = inverted ? static_cast<uint8_t>(255 - v) : v;
    }
  sim::publishFrame(gray, W, H, "gray", viewTurns());
}
}  // namespace

HalDisplay::HalDisplay() : einkDisplay(EPD_SCLK, EPD_MOSI, EPD_CS, EPD_DC, EPD_RST, EPD_BUSY) {}
HalDisplay::~HalDisplay() {}

HalDisplay::Controller HalDisplay::getController() const { return BoardConfig::ACTIVE.displayController; }

HalDisplay::GrayscaleCapabilities HalDisplay::grayscaleCapabilities(GrayscaleMode mode) const {
  if (mode == GrayscaleMode::Overlay)
    return {GrayscaleEncoding::OverlayMasks, GrayscaleBase::Combined, true, false, false};
  return {GrayscaleEncoding::AbsolutePlanes, GrayscaleBase::Combined, true, false, false};
}

void HalDisplay::begin(bool) {}

void HalDisplay::clearScreen(uint8_t color) const { memset(fb.data(), color, SIZE); }

void HalDisplay::drawImage(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h, bool) const {
  const uint16_t wb = w / 8;
  for (uint16_t row = 0; row < h && y + row < H; ++row) {
    const uint16_t dstX = x / 8;
    const uint16_t n = std::min<uint16_t>(wb, WB - dstX);
    memcpy(&fb[(y + row) * WB + dstX], &imageData[row * wb], n);
  }
}

void HalDisplay::drawImageTransparent(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                      bool) const {
  const uint16_t wb = w / 8;
  for (uint16_t row = 0; row < h && y + row < H; ++row) {
    const uint16_t dstX = x / 8;
    for (uint16_t b = 0; b < wb && dstX + b < WB; ++b) fb[(y + row) * WB + dstX + b] &= imageData[row * wb + b];
  }
}

void HalDisplay::displayBuffer(RefreshMode mode, bool) {
  publishBw(mode == FULL_REFRESH ? "full" : mode == HALF_REFRESH ? "half" : "fast");
}
void HalDisplay::displayBufferAsync(RefreshMode mode) { displayBuffer(mode, false); }
void HalDisplay::waitRefreshComplete() {}
bool HalDisplay::supportsAsyncRefresh() const { return false; }
bool HalDisplay::supportsAsyncGrayscaleBase() const { return false; }
void HalDisplay::refreshDisplay(RefreshMode mode, bool turnOffScreen) { displayBuffer(mode, turnOffScreen); }

void HalDisplay::setInverted(bool inv) { inverted = inv; }
bool HalDisplay::toggleInverted() {
  inverted = !inverted;
  return inverted;
}
bool HalDisplay::isInverted() const { return inverted; }
void HalDisplay::deepSleep() {}

uint8_t* HalDisplay::getFrameBuffer() const { return fb.data(); }

uint8_t* HalDisplay::lendFrameBufferStorage(uint32_t* sizeOut) {
  if (lent) return nullptr;
  lent = true;
  if (sizeOut) *sizeOut = SIZE;
  return fb.data();
}
void HalDisplay::returnFrameBufferStorage() {
  lent = false;
  memset(fb.data(), 0xFF, SIZE);
}

void HalDisplay::preconditionGrayscale() {}
void HalDisplay::preconditionGrayscale(uint16_t, uint16_t, uint16_t, uint16_t) {}

void HalDisplay::displayGrayscaleBase(RefreshMode, bool) {
  grayMode = GrayscaleMode::Overlay;
  grayBase = fb;
  memset(lsbPlane.data(), 0, SIZE);
  memset(msbPlane.data(), 0, SIZE);
}
bool HalDisplay::displayGrayscaleBase(GrayscaleMode mode, RefreshMode, bool) {
  grayMode = mode;
  grayBase = fb;
  memset(lsbPlane.data(), 0, SIZE);
  memset(msbPlane.data(), 0, SIZE);
  return true;
}

void HalDisplay::copyGrayscaleBuffers(const uint8_t* lsb, const uint8_t* msb) {
  memcpy(lsbPlane.data(), lsb, SIZE);
  memcpy(msbPlane.data(), msb, SIZE);
}
void HalDisplay::copyGrayscaleLsbBuffers(const uint8_t* lsb) { memcpy(lsbPlane.data(), lsb, SIZE); }
void HalDisplay::copyGrayscaleMsbBuffers(const uint8_t* msb) { memcpy(msbPlane.data(), msb, SIZE); }
void HalDisplay::cleanupGrayscaleBuffers(const uint8_t*) {}
void HalDisplay::displayGrayBuffer(bool) { publishGray(); }

void HalDisplay::writeGrayscalePlaneStrip(bool lsb, const uint8_t* rows, uint16_t yStart, uint16_t numRows) {
  auto& plane = lsb ? lsbPlane : msbPlane;
  if (yStart >= H) return;
  numRows = std::min<uint16_t>(numRows, H - yStart);
  memcpy(&plane[yStart * WB], rows, static_cast<size_t>(numRows) * WB);
}
bool HalDisplay::supportsStripGrayscale() const { return true; }
bool HalDisplay::combinesGrayscaleBase() const { return true; }

uint16_t HalDisplay::getDisplayWidth() const { return W; }
uint16_t HalDisplay::getDisplayHeight() const { return H; }
uint16_t HalDisplay::getDisplayWidthBytes() const { return WB; }
uint32_t HalDisplay::getBufferSize() const { return SIZE; }
