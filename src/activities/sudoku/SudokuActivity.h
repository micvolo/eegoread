#pragma once

#include <SudokuGame.h>
#include <SudokuSaveSlots.h>

#include <array>
#include <atomic>

#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "util/ButtonNavigator.h"

class SudokuActivity final : public Activity, private UiAppHost {
 public:
  SudokuActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Sudoku", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool acceptsRemoteInput() const override { return routingReady(); }

 private:
  enum Action : freeink::ui::ActionId { Cell = 1, Digit, Notes, Erase, New, Back };
  SudokuGame game;
  SudokuGame loadCandidate;
  SudokuSaveSlots saveSlots;
  std::array<uint8_t, SudokuGame::SAVE_BYTES> record{};
  freeink::ui::Rect grid{};
  ButtonNavigator buttons;
  int focus = 0;
  unsigned paints = 0;
  bool dirty = false;
  std::atomic<bool> saveFailed{false};
  unsigned long lastSaveAttempt = 0;

  static void screenTrampoline(UiScreen& screen, void* user);
  void buildScreen(UiScreen& screen);
  void drawGrid(UiScreen& screen);
  void drawButton(UiScreen& screen, freeink::ui::Rect rect, const char* text, Action action, int value = 0,
                  bool active = false, bool focused = false);
  bool readRecord(int slot, uint32_t& revision);
  void saveGame();
  void freshGame();
  void requestNewGame();
  void moveFocus(int delta);
  void activate(Action action, int value);
};

static_assert(sizeof(SudokuActivity) < 4096, "Sudoku activity must stay below 4 KiB");
