#pragma once

#include <ChessEngine.h>
#include <ChessGame.h>

#include <array>
#include <atomic>
#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UiAppHost.h"

class ChessActivity final : public Activity, private UiAppHost {
 public:
  ChessActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("Chess", renderer, input), UiAppHost(renderer) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool acceptsRemoteInput() const override { return routingReady(); }

 private:
  enum Action : freeink::ui::ActionId { Board = 1, New, Undo };
  enum class Prompt : uint8_t { None, Mode, Level, Promotion };

  ChessGame game;
  std::unique_ptr<OptionPopup> popup;
  std::array<uint8_t, ChessGame::SAVE_BYTES> record{};
  freeink::ui::Rect board{};
  Prompt prompt = Prompt::None;
  Prompt nextPrompt = Prompt::None;
  int8_t selected = -1;  // square of the chosen piece
  int8_t cursor = -1;    // button focus; -1 until Up/Down is used
  int8_t promotionTo = -1;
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
  int focusList(int8_t* out) const;
  void stepCursor(int direction);
  void tapSquare(int square);
  void confirmCursor();
  void tryMove(int to);
  void playMove(chess::Move move);
  uint8_t undoPlies() const;
  void undoMove();
  void runEngine();
  void openPrompt(Prompt kind);
  void onPromptChoice(Prompt kind, int choice);
  bool loadGame();
  void markDirty() { dirty = savePending = true; }
  void saveGame(bool force = false);
};

static_assert(sizeof(ChessActivity) < 8192, "Chess activity must stay below 8 KiB");
