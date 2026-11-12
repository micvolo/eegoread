#pragma once

#include <SudokuGame.h>
#include <SudokuSaveSlots.h>

#include <array>
#include <atomic>

#include "SudokuInput.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UiAppHost.h"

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
  bool usesNumberButtons() const override { return true; }

 private:
  enum Action : freeink::ui::ActionId { Cell = 1, Digit, Notes, New };
  SudokuGame game;
  SudokuInput input;
  std::unique_ptr<OptionPopup> newPopup;
  SudokuGame loadCandidate;
  SudokuSaveSlots saveSlots;
  std::array<uint8_t, SudokuGame::SAVE_BYTES> record{};
  freeink::ui::Rect grid{};
  unsigned paints = 0;
  bool dirty = false;
  std::atomic<bool> saveFailed{false};
  unsigned long lastSaveAttempt = 0;

  static void screenTrampoline(UiScreen& screen, void* user);
  void buildScreen(UiScreen& screen);
  void drawGrid(UiScreen& screen);
  bool readRecord(int slot, uint32_t& revision);
  void saveGame();
  void freshGame(SudokuGame::Difficulty difficulty = SudokuGame::Difficulty::Medium);
  void requestNewGame();
  void activate(Action action, int value);
};

static_assert(sizeof(SudokuActivity) < 4096, "Sudoku activity must stay below 4 KiB");

static_assert(sizeof(OptionPopup) < 2048, "Sudoku popup must stay below 2 KiB");
