#pragma once

#include <CheckersGame.h>

#include <array>
#include <atomic>
#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UiAppHost.h"

class CheckersActivity final : public Activity, private UiAppHost {
 public:
  CheckersActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Checkers", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum Action : freeink::ui::ActionId { Board = 1, New, Undo };
  enum class Prompt : uint8_t { None, Mode, Level };

  CheckersGame game;
  std::unique_ptr<OptionPopup> popup;
  std::array<uint8_t, CheckersGame::SAVE_BYTES> record{};
  freeink::ui::Rect board{};
  Prompt nextPrompt = Prompt::None;
  int8_t selected = -1;  // chosen piece square (or current landing square in a capture chain)
  int8_t cursor = -1;    // button focus; -1 until Up/Down is used
  uint8_t chainPath[13]{};
  uint8_t chainLen = 0;
  uint64_t chainCaptured = 0;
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
  uint64_t movablePieces() const;
  uint64_t nextTargets() const;
  int focusList(int8_t* out) const;
  void clearSelection();
  void stepCursor(int direction);
  bool stepInto(int square);
  void tapSquare(int square);
  void confirmCursor();
  void playMove(const checkers::Move& move);
  uint8_t undoPlies() const;
  void undoMove();
  void runEngine();
  void openPrompt(Prompt kind);
  void onPromptChoice(Prompt kind, int choice);
  bool loadGame();
  void markDirty() { dirty = savePending = true; }
  void saveGame(bool force = false);
};

static_assert(sizeof(CheckersActivity) < 8192, "Checkers activity must stay below 8 KiB");
