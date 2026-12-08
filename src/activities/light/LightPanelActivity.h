#pragma once

#include <GfxRenderer.h>

#include "activities/Activity.h"
#include "components/UiAppHost.h"

// Quick panel: a sheet over whatever is on screen, always upright (portrait),
// opened by holding a side key. Rows of tap targets: light 0/5/10/50/100
// (0 = off) and tone 0/50/100 on lit units, then reading rotation. Up/down keys
// step the light; a tap below the sheet or a swipe up closes it. Changes apply
// at once and are saved when the panel closes.
class LightPanelActivity final : public Activity, private UiAppHost {
 public:
  LightPanelActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Light", renderer, input), UiAppHost(renderer) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isLightPanel() const override { return true; }

 private:
  enum Action : freeink::ui::ActionId { Light = 1, Tone, Rotation, Dismiss };

  static void screenTrampoline(UiScreen& screen, void* user);
  static void actionTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiScreen& screen);
  void onAction(const freeink::ui::ActionEvent& event);
  void setLevel(uint8_t level);
  void close();

  GfxRenderer::Orientation savedOrientation = GfxRenderer::Orientation::Portrait;
  uint8_t level = 0;  // shown light: 0 when off, else the brightness
  uint8_t warmth = 50;
  bool closing = false;
};
