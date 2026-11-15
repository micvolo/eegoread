#include "EegoreadSettings.h"

#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>

#include "I18nKeys.h"
#include "ReaderFontSizes.h"
#include "ReaderLineSpacing.h"
#include "fontIds.h"

void EegoreadSettings::validateFrontButtonMapping(EegoreadSettings& settings) {
  const uint8_t mapping[] = {settings.frontButtonBack, settings.frontButtonConfirm, settings.frontButtonLeft,
                             settings.frontButtonRight};
  for (size_t i = 0; i < 4; i++) {
    for (size_t j = i + 1; j < 4; j++) {
      if (mapping[i] == mapping[j]) {
        settings.frontButtonBack = FRONT_HW_BACK;
        settings.frontButtonConfirm = FRONT_HW_CONFIRM;
        settings.frontButtonLeft = FRONT_HW_LEFT;
        settings.frontButtonRight = FRONT_HW_RIGHT;
        return;
      }
    }
  }
}

// Only what can change while the device is in use is saved; everything else
// is a default here or forced on boot in main.cpp (there is no settings UI).
void EegoreadSettings::toJson(JsonDocument& doc) const {
  doc["language"] = (language < getLanguageCount()) ? LANGUAGE_CODES[language] : "EN";
  doc["sleepTimeoutMinutes"] = sleepTimeoutMinutes;
  doc["frontlightBrightness"] = frontlightBrightness;
  doc["frontlightWarmth"] = frontlightWarmth;
  doc["orientation"] = orientation;
  doc["frontlightOn"] = frontlightOn;
  doc["frontlightRestoreOnWake"] = frontlightRestoreOnWake;
}

bool EegoreadSettings::fromJson(JsonVariantConst doc) {
  if (doc["language"].is<const char*>()) {
    language = static_cast<uint8_t>(I18n::languageFromCode(doc["language"].as<const char*>()));
  }
  const uint8_t savedOrientation = doc["orientation"] | orientation;
  orientation = savedOrientation == PORTRAIT ? PORTRAIT : LANDSCAPE_CCW;
  sleepTimeoutMinutes = doc["sleepTimeoutMinutes"] | sleepTimeoutMinutes;
  frontlightBrightness = std::min<uint8_t>(doc["frontlightBrightness"] | frontlightBrightness, 100);
  frontlightWarmth = std::min<uint8_t>(doc["frontlightWarmth"] | frontlightWarmth, 100);
  frontlightOn = (doc["frontlightOn"] | frontlightOn) != 0;
  frontlightRestoreOnWake = (doc["frontlightRestoreOnWake"] | frontlightRestoreOnWake) != 0;
  return true;
}

EegoreadSettings::StatusBarSpec EegoreadSettings::statusBarSpec() const {
  StatusBarSpec spec;
  spec.showChapterPageCount = statusBarChapterPageCount != 0;
  spec.showBookProgressPercent = statusBarBookProgressPercentage != 0;
  spec.titleMode = statusBarTitle;
  spec.showBattery = false;
  spec.showBatteryPercent = false;
  spec.clockMode = statusBarClock;
  spec.clock12h = clockFormat == 1;
  spec.progressBarMode = statusBarProgressBar;
  spec.progressBarHeightPx =
      statusBarProgressBar != HIDE_PROGRESS ? static_cast<uint8_t>((statusBarProgressBarThickness + 1) * 2) : 0;
  spec.xtcMode = xtcStatusBarMode;
  return spec;
}

ReaderRenderSpec EegoreadSettings::readerRenderSpec(const uint16_t viewportWidth,
                                                      const uint16_t viewportHeight) const {
  ReaderRenderSpec spec;
  spec.fontId = getReaderFontId();
  spec.lineCompression = getReaderLineCompression();
  spec.characterSpacing = getCharacterSpacing();
  spec.wordSpacingPercent = wordSpacing;
  spec.extraParagraphSpacing = extraParagraphSpacing != 0;
  spec.paragraphIndentSpaces = paragraphIndentSpaces;
  spec.paragraphAlignment = paragraphAlignment;
  spec.viewportWidth = viewportWidth;
  spec.viewportHeight = viewportHeight;
  spec.hyphenationEnabled = hyphenationEnabled != 0;
  spec.embeddedStyle = embeddedStyle != 0;
  // Same layout as Display, so switching between them keeps the section cache.
  spec.imageRendering = imageRendering == IMAGES_DISPLAY_BW ? static_cast<uint8_t>(IMAGES_DISPLAY) : imageRendering;
  spec.focusReadingEnabled = focusReadingEnabled != 0;
  return spec;
}

float EegoreadSettings::getReaderLineCompression() const {
  return LINE_SPACING_MULTIPLIERS[lineSpacing < LINE_COMPRESSION_COUNT ? lineSpacing : LINE_SPACING_120];
}

unsigned long EegoreadSettings::getSleepTimeoutMs() const {
  if (sleepTimeoutMinutes >= SLEEP_TIMEOUT_NEVER_MINUTES) return 0UL;
  const uint8_t minutes =
      std::clamp(sleepTimeoutMinutes, MIN_SLEEP_TIMEOUT_MINUTES, static_cast<uint8_t>(SLEEP_TIMEOUT_NEVER_MINUTES - 1));
  return static_cast<unsigned long>(minutes) * 60UL * 1000UL;
}

int EegoreadSettings::getRefreshFrequency() const {
  switch (refreshFrequency) {
    case REFRESH_1:
      return 1;
    case REFRESH_5:
      return 5;
    case REFRESH_10:
      return 10;
    case REFRESH_15:
    default:
      return 15;
    case REFRESH_30:
      return 30;
    case REFRESH_NEVER:
      // Effectively disables the periodic full refresh; the page counter
      // counts down from here and never reaches the threshold in practice.
      return std::numeric_limits<int>::max();
  }
}

int EegoreadSettings::getReaderFontId() const {
  // Literata only exists at BUILTIN_READER_POINT_SIZES.
  const uint8_t pt =
      snapToNearestPointSize(BUILTIN_READER_POINT_SIZES, std::size(BUILTIN_READER_POINT_SIZES), fontPointSize);
  switch (pt) {
    case 12:
      return LITERATA_12_FONT_ID;
    case 16:
      return LITERATA_16_FONT_ID;
    case 18:
      return LITERATA_18_FONT_ID;
    case 14:
    default:
      return LITERATA_14_FONT_ID;
  }
}
