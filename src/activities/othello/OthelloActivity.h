#pragma once

#include <OthelloGame.h>

#include <array>
#include <atomic>
#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UiAppHost.h"

class OthelloActivity final : public Activity, private UiAppHost {
 public:
  OthelloActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Othello", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool acceptsRemoteInput() const override { return routingReady(); }

 private:
  enum Action : freeink::ui::ActionId { Board = 1, New, Undo };
  enum class Prompt : uint8_t { None, Mode, Level };

  OthelloGame game;
  std::unique_ptr<OptionPopup> popup;
  std::array<uint8_t, OthelloGame::SAVE_BYTES> record{};
  freeink::ui::Rect board{};
  Prompt nextPrompt = Prompt::None;
  int8_t cursor = -1;  // button focus; -1 until Up/Down is used
  unsigned paints = 0;
  bool dirty = false;
  bool savePending = false;
  std::atomic<bool> thinking{false};
  std::atomic<bool> saveFailed{false};

  static void screenTrampoline(UiScreen& screen, void* user);
  void buildScreen(UiScreen& screen);
  void drawBoard(UiScreen& screen);
  const char* statusText() const;
  int squareAt(int x, int y) const;
  freeink::ui::Rect squareRect(int square) const;
  bool humanToMove() const { return !game.over() && !game.engineToMove(); }
  void stepCursor(int direction);
  void playMove(int square);
  void runEngine();
  void openPrompt(Prompt kind);
  void onPromptChoice(Prompt kind, int choice);
  bool loadGame();
  void markDirty() { dirty = savePending = true; }
  void saveGame(bool force = false);
};

static_assert(sizeof(OthelloActivity) < 8192, "Othello activity must stay below 8 KiB");
