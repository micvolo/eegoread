#include "LightPanelActivity.h"

#include <HalDisplay.h>
#include <HalFrontlight.h>
#include <I18n.h>

#include <algorithm>
#include <cstdlib>

#include "EegoreadSettings.h"
#include "components/UiAppHelpers.h"

namespace fui = freeink::ui;

namespace {
constexpr uint8_t LIGHT_STEPS[] = {0, 5, 10, 50, 100};
constexpr const char* LIGHT_STEP_LABELS[] = {"0", "5", "10", "50", "100"};
constexpr int LIGHT_STEP_COUNT = 5;

constexpr uint8_t TONE_STEPS[] = {0, 50, 100};
constexpr const char* TONE_STEP_LABELS[] = {"0", "50", "100"};
constexpr int TONE_STEP_COUNT = 3;

bool isPortrait() {
  return SETTINGS.orientation == EegoreadSettings::PORTRAIT || SETTINGS.orientation == EegoreadSettings::INVERTED;
}

// The nearest step, so an older in-between value still shows a choice.
int stepIndex(const uint8_t* steps, const int count, const uint8_t value) {
  int best = 0;
  for (int i = 1; i < count; ++i) {
    if (std::abs(steps[i] - value) < std::abs(steps[best] - value)) best = i;
  }
  return best;
}
}  // namespace

void LightPanelActivity::onEnter() {
  // Always upright, even when opened over a rotated book; onExit restores the
  // underlying screen's orientation.
  savedOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  Activity::onEnter();
  level = Frontlight.isOn() ? Frontlight.brightness() : 0;
  warmth = Frontlight.warmth();
  resetUi();
  app.setScreen(&LightPanelActivity::screenTrampoline, this);
  for (const auto action : {Light, Tone, Rotation, Dismiss}) {
    app.on(action, &LightPanelActivity::actionTrampoline, this);
  }
  requestUpdate();
}

void LightPanelActivity::onExit() {
  const bool on = level > 0;
  const uint8_t brightness = on ? level : SETTINGS.frontlightBrightness;
  if (SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
      (SETTINGS.frontlightOn != 0) != on) {
    SETTINGS.frontlightBrightness = brightness;
    SETTINGS.frontlightWarmth = warmth;
    SETTINGS.frontlightOn = on ? 1 : 0;
    SETTINGS.saveToFile();
  }
  renderer.setOrientation(savedOrientation);
  Activity::onExit();
}

void LightPanelActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<LightPanelActivity*>(user)->buildScreen(screen);
}

void LightPanelActivity::actionTrampoline(const fui::ActionEvent& event, void* user) {
  static_cast<LightPanelActivity*>(user)->onAction(event);
}

void LightPanelActivity::onAction(const fui::ActionEvent& event) {
  switch (event.action) {
    case Light:
      setLevel(LIGHT_STEPS[event.value]);
      break;
    case Tone:
      if (warmth == TONE_STEPS[event.value]) return;
      warmth = TONE_STEPS[event.value];
      Frontlight.setWarmth(warmth);
      requestUpdate();
      break;
    case Rotation: {
      const uint8_t next = event.value == 0 ? EegoreadSettings::PORTRAIT : EegoreadSettings::LANDSCAPE_CCW;
      if (SETTINGS.orientation != next) {
        // The reader underneath reflows on its next loop; the panel would
        // only cover a page laid out for the old frame, so it steps aside.
        SETTINGS.orientation = next;
        SETTINGS.saveToFile();
      }
      close();
      break;
    }
    case Dismiss:
      close();
      break;
    default:
      break;
  }
}

void LightPanelActivity::setLevel(const uint8_t next) {
  if (next == level) return;
  level = next;
  if (level > 0) Frontlight.setBrightness(level);
  Frontlight.setOn(level > 0);
  requestUpdate();
}

void LightPanelActivity::close() {
  if (closing) return;
  closing = true;
  finish();
}

void LightPanelActivity::loop() {
  if (routeTouch(mappedInput)) return;
  if (mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  // Up/down walk the light steps; from an in-between level, to the next one.
  if (!Frontlight.present()) return;
  using B = MappedInputManager::Button;
  if (mappedInput.wasReleased(B::Up) || mappedInput.wasReleased(B::PageBack)) {
    for (const auto step : LIGHT_STEPS) {
      if (step > level) return setLevel(step);
    }
  } else if (mappedInput.wasReleased(B::Down) || mappedInput.wasReleased(B::PageForward)) {
    for (int i = LIGHT_STEP_COUNT - 1; i >= 0; --i) {
      if (LIGHT_STEPS[i] < level) return setLevel(LIGHT_STEPS[i]);
    }
  }
}

void LightPanelActivity::buildScreen(UiScreen& screen) {
  const auto& theme = screen.theme();
  auto& target = screen.target();
  const int16_t side = std::max<int16_t>(28, theme.listSidePadding);
  const int16_t rowH = static_cast<int16_t>(target.lineHeight(theme.bodyText.font) + 2 * theme.spaceMd);
  const bool light = Frontlight.present();
  const bool tone = light && Frontlight.hasColorTemperature();
  const int rows = 1 + (light ? 1 : 0) + (tone ? 1 : 0);

  fui::SheetProps sheet;
  sheet.radius = 0;
  sheet.ruleWidth = 1;
  sheet.grabberWidth = 0;
  sheet.grabberHeight = 0;
  sheet.grabberInset = 0;
  sheet.grabberMargin = theme.spaceMd;
  sheet.dismissAction = Dismiss;
  screen.sheet(sheet, static_cast<int16_t>(screen.contentRect().y + theme.spaceMd + rows * rowH + theme.spaceMd));
  screen.insetContent(fui::Insets{0, side, 0, side});
  screen.spacer(theme.spaceMd);

  auto style = theme.bodyText;
  style.bold = false;
  style.align = fui::TextAlign::Left;
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  const int16_t gap = static_cast<int16_t>(2 * theme.spaceLg);

  // One row: label on the left, choices packed to the right edge; the active
  // choice is underlined, and each choice is a tap target the row's height.
  const auto row = [&](const char* label, const char* const* choices, const int count, const int selected,
                       const fui::ActionId action) {
    const fui::Rect r = screen.takeTop(rowH);
    target.text(r, label, style);
    int16_t x = r.right();
    for (int i = count - 1; i >= 0; --i) {
      const int16_t w = target.measureText(style.font, choices[i], style).width;
      x = static_cast<int16_t>(x - w);
      target.text(fui::Rect{x, r.y, w, r.height}, choices[i], style);
      if (i == selected) {
        const int16_t y = static_cast<int16_t>(r.y + (r.height + target.lineHeight(style.font)) / 2);
        target.line(fui::Point{x, y}, fui::Point{static_cast<int16_t>(x + w), y}, 2, ink);
      }
      const fui::Rect hit{static_cast<int16_t>(x - gap / 2), r.y, static_cast<int16_t>(w + gap), r.height};
      screen.frame().hit(hit, action, static_cast<int16_t>(i), fui::InputTouch);
      x = static_cast<int16_t>(x - gap);
    }
  };

  if (light) row(tr(STR_FRONTLIGHT), LIGHT_STEP_LABELS, LIGHT_STEP_COUNT, stepIndex(LIGHT_STEPS, LIGHT_STEP_COUNT, level), Light);
  if (tone) row(tr(STR_WARMTH), TONE_STEP_LABELS, TONE_STEP_COUNT, stepIndex(TONE_STEPS, TONE_STEP_COUNT, warmth), Tone);
  const char* rotations[] = {tr(STR_PORTRAIT), tr(STR_LANDSCAPE)};
  row(tr(STR_ROTATION), rotations, 2, isPortrait() ? 0 : 1, Rotation);
}

void LightPanelActivity::render(RenderLock&&) {
  // No clear: the sheet hangs over the screen it was pulled down on.
  renderUi();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
