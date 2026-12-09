#include "CheckersActivity.h"

#include <Arduino.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdio>

#include "activities/ActivityManager.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/themes/BaseTheme.h"
#include "util/TaskWatchdog.h"

namespace fui = freeink::ui;
constexpr checkers::Color WHITE = checkers::White;
constexpr checkers::Color BLACK = checkers::Black;

namespace {
constexpr const char* SAVE_PATH = "/.crosspoint/checkers.bin";
constexpr const char* SAVE_TMP = "/.crosspoint/checkers.tmp";
// Print-diagram hatching for dark squares: 1 px diagonals every 4 px (matches Chess).
constexpr uint8_t HATCH[] = {0x80, 0x40, 0x20, 0x10};
constexpr fui::BitmapRef HATCH_BITMAP{HATCH, 4, 4, fui::BitmapFormat::BW1, true};
constexpr StrId LEVEL_NAMES[] = {StrId::STR_CHESS_EASY, StrId::STR_CHESS_MEDIUM, StrId::STR_CHESS_HARD};

uint32_t engineClock() { return millis(); }
void engineYield() {
  resetTaskWatchdogIfSubscribed();
  vTaskDelay(1);
}
int16_t i16(const int value) { return static_cast<int16_t>(value); }

void drawPiece(fui::DrawTarget& target, const fui::Rect& rect, const bool white, const bool king,
               const bool flipCrown) {
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const auto paper = fui::Paint::solid(fui::Color::White);
  const int size = rect.width;
  const int disc = size - std::max(10, size / 6);
  const uint8_t radius = static_cast<uint8_t>(std::min(255, disc / 2));
  const fui::Rect d{i16(rect.x + (size - disc) / 2), i16(rect.y + (size - disc) / 2), i16(disc), i16(disc)};

  const int inset = std::max(6, disc / 6);
  const fui::Rect inner = d.inset(fui::Insets{i16(inset), i16(inset), i16(inset), i16(inset)});
  const uint8_t innerRadius = static_cast<uint8_t>(std::min(255, std::max(0, inner.width / 2)));

  if (white) {
    target.fill(d, paper, radius);
    target.stroke(d, ink, 3, radius);
    target.stroke(inner, ink, 2, innerRadius);
  } else {
    // Paper halo separates dark pieces cleanly from the hatched dark squares.
    const fui::Rect halo = d.inset(fui::Insets{-2, -2, -2, -2});
    target.fill(halo, paper, static_cast<uint8_t>(std::min(255, halo.width / 2)));
    target.fill(d, ink, radius);
    target.stroke(inner, paper, 2, innerRadius);
  }

  if (king) {
    const int cx = d.x + disc / 2;
    const int cy = d.y + disc / 2;
    const int cw = std::max(16, disc * 42 / 100);
    const int hw = cw / 2;
    const int ch = std::max(12, disc * 30 / 100);
    const int bandH = std::max(4, ch / 4);
    const int dir = flipCrown ? -1 : 1;
    const int yBot = cy + dir * (ch / 2);
    const int yBandTop = yBot - dir * bandH;
    const int yTop = cy - dir * (ch / 2);
    const int ySideTop = yTop + dir * std::max(2, ch / 5);
    const auto crown = white ? ink : paper;
    target.fill(fui::Rect{i16(cx - hw), i16(std::min(yBot, yBandTop)), i16(cw), i16(bandH)}, crown);
    target.triangle({i16(cx - hw), i16(yBandTop)}, {i16(cx - hw), i16(ySideTop)}, {i16(cx - hw / 4), i16(yBandTop)},
                    crown);
    target.triangle({i16(cx - hw / 2), i16(yBandTop)}, {i16(cx), i16(yTop)}, {i16(cx + hw / 2), i16(yBandTop)}, crown);
    target.triangle({i16(cx + hw / 4), i16(yBandTop)}, {i16(cx + hw), i16(ySideTop)}, {i16(cx + hw), i16(yBandTop)},
                    crown);
  }
}
}  // namespace

void CheckersActivity::onEnter() {
  Activity::onEnter();
  HeaderBackTapTarget::clear();
  resetUi();
  app.setScreen(&CheckersActivity::screenTrampoline, this);
  if (!loadGame()) {
    game.start(CheckersGame::Mode::OnePlayer, 1);
    markDirty();
  }
  clearSelection();
  requestUpdate();
}

void CheckersActivity::onExit() {
  closeRouting();
  saveGame(true);
  Activity::onExit();
}

void CheckersActivity::prepareForSleep() { saveGame(true); }

bool CheckersActivity::loadGame() {
  HalFile file;
  if (!Storage.openFileForRead("CHK", SAVE_PATH, file)) return false;
  const bool read =
      file.size() == record.size() && file.read(record.data(), record.size()) == static_cast<int>(record.size());
  file.close();
  if (read && game.decode(record)) return true;
  LOG_ERR("CHK", "Invalid save");
  return false;
}

void CheckersActivity::saveGame(const bool force) {
  if (!dirty || (!force && !savePending)) return;
  savePending = false;
  game.encode(record);
  bool ok = Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file;
  if (ok) ok = Storage.openFileForWrite("CHK", SAVE_TMP, file);
  if (ok) {
    ok = file.write(record.data(), record.size()) == record.size();
    file.flush();
    ok = file.close() && ok;
  }
  // The previous save stays in place until the new one is complete.
  if (ok) ok = Storage.replaceFile(SAVE_TMP, SAVE_PATH);
  saveFailed.store(!ok);
  if (ok)
    dirty = false;
  else
    LOG_ERR("CHK", "Save failed");
}

void CheckersActivity::clearSelection() {
  selected = -1;
  cursor = -1;
  chainLen = 0;
  chainCaptured = 0;
}

void CheckersActivity::openPrompt(const Prompt kind) {
  if (!popup) popup = makeUniqueNoThrow<OptionPopup>();
  if (!popup) {
    LOG_ERR("CHK", "OOM: popup");
    return;
  }
  const auto choose = [this, kind](int choice) { onPromptChoice(kind, choice); };
  switch (kind) {
    case Prompt::Mode: {
      // Back or a tap outside cancels; no Cancel row.
      const char* options[] = {tr(STR_CHESS_ONE_PLAYER), tr(STR_CHESS_TWO_PLAYERS)};
      popup->show(tr(STR_CHESS_NEW_GAME), options, 2, 0, choose);
      break;
    }
    case Prompt::Level: {
      const char* options[] = {I18N.get(LEVEL_NAMES[0]), I18N.get(LEVEL_NAMES[1]), I18N.get(LEVEL_NAMES[2])};
      popup->show(tr(STR_CHESS_LEVEL), options, 3, game.level(), choose);
      popup->markCurrentChoice();
      break;
    }
    case Prompt::None:
      break;
  }
  app.clearTapFlash();
  requestUpdate();
}

// Runs inside OptionPopup's callback: a follow-up popup opens from loop().
void CheckersActivity::onPromptChoice(const Prompt kind, const int choice) {
  if (choice < 0) return;
  if (kind == Prompt::Mode && choice == 0) {
    nextPrompt = Prompt::Level;
    return;
  }
  if (kind == Prompt::Mode)
    game.start(CheckersGame::Mode::TwoPlayers, game.level());
  else
    game.start(CheckersGame::Mode::OnePlayer, static_cast<uint8_t>(choice));
  clearSelection();
  markDirty();
}

void CheckersActivity::playMove(const checkers::Move& move) {
  if (!game.play(move)) return;
  clearSelection();
  markDirty();
}

uint8_t CheckersActivity::undoPlies() const {
  return game.mode() == CheckersGame::Mode::OnePlayer && game.board().side == WHITE ? 2 : 1;
}

void CheckersActivity::undoMove() {
  if (chainLen > 0) {
    clearSelection();
    return;
  }
  const uint8_t plies = undoPlies();
  if (!game.canUndo(plies)) return;
  for (uint8_t i = 0; i < plies; ++i) game.undo();
  clearSelection();
  markDirty();
}

uint64_t CheckersActivity::movablePieces() const {
  if (!humanToMove()) return 0;
  checkers::Move moves[checkers::MAX_MOVES];
  const int count = game.board().legalMoves(moves);
  uint64_t mask = 0;
  for (int i = 0; i < count; ++i) mask |= 1ULL << moves[i].from();
  return mask;
}

uint64_t CheckersActivity::nextTargets() const {
  if (selected < 0 || !humanToMove()) return 0;
  checkers::Move moves[checkers::MAX_MOVES];
  const int count = game.board().legalMoves(moves);
  uint64_t mask = 0;
  for (int i = 0; i < count; ++i) {
    const checkers::Move& m = moves[i];
    if (chainLen == 0) {
      if (m.steps[0] == static_cast<uint8_t>(selected)) mask |= 1ULL << m.steps[1];
    } else {
      if (m.len <= chainLen) continue;
      bool match = true;
      for (uint8_t s = 0; s <= chainLen; ++s) {
        if (m.steps[s] != chainPath[s]) {
          match = false;
          break;
        }
      }
      if (match) mask |= 1ULL << m.steps[chainLen + 1];
    }
  }
  return mask;
}

bool CheckersActivity::stepInto(const int square) {
  if (selected < 0 || square < 0 || square > 63 || !humanToMove()) return false;
  checkers::Move moves[checkers::MAX_MOVES];
  const int count = game.board().legalMoves(moves);
  const uint8_t nextStep = static_cast<uint8_t>(chainLen + 1);
  int matchIdx = -1;
  for (int i = 0; i < count; ++i) {
    const checkers::Move& m = moves[i];
    if (m.len < nextStep) continue;
    bool match = true;
    if (chainLen == 0) {
      match = m.steps[0] == static_cast<uint8_t>(selected);
    } else {
      for (uint8_t s = 0; s <= chainLen; ++s) {
        if (m.steps[s] != chainPath[s]) {
          match = false;
          break;
        }
      }
    }
    if (match && m.steps[nextStep] == static_cast<uint8_t>(square)) {
      matchIdx = i;
      if (m.len == nextStep) {
        playMove(m);
        return true;
      }
    }
  }
  if (matchIdx < 0) return false;
  // Multi-capture continues from the intermediate landing square.
  if (chainLen == 0) chainPath[0] = static_cast<uint8_t>(selected);
  const int prev = chainPath[chainLen];
  const int mid = (prev + square) / 2;
  chainPath[++chainLen] = static_cast<uint8_t>(square);
  chainCaptured |= 1ULL << mid;
  selected = static_cast<int8_t>(square);
  cursor = -1;
  return true;
}

void CheckersActivity::tapSquare(const int square) {
  if (square < 0 || !humanToMove()) return;
  if (chainLen > 0) {
    if (square == selected) {
      clearSelection();
      return;
    }
    stepInto(square);
    return;
  }
  if (selected >= 0 && stepInto(square)) return;
  const uint64_t movable = movablePieces();
  if (movable & (1ULL << square)) {
    selected = static_cast<int8_t>(square == selected ? -1 : square);
    cursor = -1;
    return;
  }
  if (selected >= 0) {
    selected = -1;
    cursor = -1;
  }
}

// Focusable squares in reading order: movable pieces, or the chosen piece's next targets.
int CheckersActivity::focusList(int8_t* out) const {
  const uint64_t mask = selected < 0 ? movablePieces() : nextTargets();
  int total = 0;
  for (int rank = 7; rank >= 0; --rank)
    for (int file = 0; file < 8; ++file)
      if (mask & (1ULL << (rank * 8 + file))) out[total++] = static_cast<int8_t>(rank * 8 + file);
  return total;
}

void CheckersActivity::stepCursor(const int direction) {
  int8_t squares[64];
  const int count = focusList(squares);
  if (count == 0) return;
  int index = -1;
  for (int i = 0; i < count; ++i)
    if (squares[i] == cursor) index = i;
  index = index < 0 ? (direction > 0 ? 0 : count - 1) : (index + direction + count) % count;
  cursor = squares[index];
}

void CheckersActivity::confirmCursor() {
  if (cursor < 0 || !humanToMove()) return;
  if (selected < 0) {
    selected = cursor;
    cursor = -1;
    stepCursor(1);
    return;
  }
  if (stepInto(cursor) && chainLen > 0) stepCursor(1);
}

void CheckersActivity::runEngine() {
  thinking.store(true);
  // Search while the thinking frame refreshes. The engine reads a copy;
  // applying its move below still waits for the renderer's lock.
  const UBaseType_t priority = uxTaskPriorityGet(nullptr);
  requestUpdate(/*immediate=*/true);
  // Give rasterization a head start until its first hardware wait, then
  // restore normal search priority so timed levels keep their CPU budget.
  if (priority > 0) {
    vTaskPrioritySet(nullptr, priority - 1);
    vTaskPrioritySet(nullptr, priority);
  }
  const checkers::Move move = checkers::bestMove(game.board(), game.level(), esp_random(), engineClock, engineYield);
  RenderLock lock;
  thinking.store(false);
  playMove(move);
  requestUpdate();
}

void CheckersActivity::loop() {
  if (popup && popup->isActive()) {
    {
      RenderLock lock;
      popup->handleInput(mappedInput, [this] { requestUpdate(); });
    }
    saveGame();
    return;
  }
  if (nextPrompt != Prompt::None) {
    RenderLock lock;
    const Prompt kind = nextPrompt;
    nextPrompt = Prompt::None;
    openPrompt(kind);
    return;
  }
  if (game.engineToMove()) {
    runEngine();
    saveGame();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    RenderLock lock;
    if (selected >= 0 || cursor >= 0 || chainLen > 0) {
      clearSelection();
      requestUpdate();
    } else {
      activityManager.goHome();
    }
    return;
  }
  bool changed = false;
  bool newGame = false;
  int touchX, touchY;
  const bool hasInput = mappedInput.wasScreenTouchDown(touchX, touchY) || mappedInput.wasScreenTouchReleased() ||
                        mappedInput.wasReleased(MappedInputManager::Button::NavNext) ||
                        mappedInput.wasReleased(MappedInputManager::Button::NavPrevious) ||
                        mappedInput.wasReleased(MappedInputManager::Button::Confirm);
  // Poll input while the panel refreshes; an idle pass must not wait for rendering.
  if (hasInput) {
    RenderLock lock;
    if (!routingReady()) return;
    const auto touch = routeTouch(mappedInput);
    app.clearTapFlash();
    if (touch) {
      if (touch.event.action == New) {
        newGame = true;
      } else if (touch.event.action == Undo) {
        undoMove();
        changed = true;
      } else if (touch.event.action == Board && humanToMove()) {
        const int8_t prevSelected = selected;
        const int8_t prevCursor = cursor;
        const uint8_t prevChain = chainLen;
        const uint64_t prevHash = game.board().hash();
        tapSquare(squareAt(touch.snap.touchX, touch.snap.touchY));
        changed = selected != prevSelected || cursor != prevCursor || chainLen != prevChain ||
                  game.board().hash() != prevHash;
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavNext)) {
      const int8_t prev = cursor;
      stepCursor(1);
      changed = cursor != prev;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavPrevious)) {
      const int8_t prev = cursor;
      stepCursor(-1);
      changed = cursor != prev;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      const int8_t prevSelected = selected;
      const int8_t prevCursor = cursor;
      const uint8_t prevChain = chainLen;
      const uint64_t prevHash = game.board().hash();
      confirmCursor();
      changed = selected != prevSelected || cursor != prevCursor || chainLen != prevChain ||
                game.board().hash() != prevHash;
    }
  }
  if (newGame) {
    RenderLock lock;
    openPrompt(Prompt::Mode);
    return;
  }
  if (changed) requestUpdate();
  saveGame();
}

void CheckersActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer), tr(STR_CHECKERS));
  renderUi();
  if (popup && popup->isActive()) popup->render(renderer);
  if (++paints >= 20) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    paints = 0;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void CheckersActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<CheckersActivity*>(user)->buildScreen(screen);
}

fui::Rect CheckersActivity::squareRect(const int square) const {
  const int size = board.width / 8;
  return {i16(board.x + (square & 7) * size), i16(board.y + (7 - (square >> 3)) * size), i16(size), i16(size)};
}

int CheckersActivity::squareAt(int x, int y) const {
  x -= board.x;
  y -= board.y;
  if (board.width <= 0 || x < 0 || y < 0 || x >= board.width || y >= board.height) return -1;
  return (7 - y * 8 / board.height) * 8 + x * 8 / board.width;
}

const char* CheckersActivity::statusText() const {
  switch (game.status()) {
    case CheckersGame::Status::WhiteWins:
      return tr(STR_OTHELLO_WHITE_WINS);
    case CheckersGame::Status::BlackWins:
      return tr(STR_OTHELLO_BLACK_WINS);
    case CheckersGame::Status::Draw:
      return tr(STR_CHESS_DRAW);
    case CheckersGame::Status::Playing:
      break;
  }
  if (saveFailed.load()) return tr(STR_CHESS_SAVE_FAILED);
  if (thinking.load()) return tr(STR_CHESS_THINKING);
  const auto& b = game.board();
  if (b.hasCapture()) {
    if (game.mode() == CheckersGame::Mode::OnePlayer) return tr(STR_CHECKERS_MUST_CAPTURE);
    return b.side == WHITE ? tr(STR_CHECKERS_WHITE_CAPTURE) : tr(STR_CHECKERS_BLACK_CAPTURE);
  }
  if (game.mode() == CheckersGame::Mode::OnePlayer) return tr(STR_CHESS_YOUR_MOVE);
  return b.side == WHITE ? tr(STR_CHESS_WHITE_TO_MOVE) : tr(STR_CHESS_BLACK_TO_MOVE);
}

void CheckersActivity::drawBoard(UiScreen& screen) {
  auto& target = screen.target();
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const auto paper = fui::Paint::solid(fui::Color::White);
  const auto& b = game.board();
  const int size = board.width / 8;

  // Build visual piece bitboards (applying any in-progress multi-capture chain).
  uint64_t whitePieces = b.pieces[WHITE];
  uint64_t blackPieces = b.pieces[BLACK];
  uint64_t kings = b.kings;
  if (chainLen > 0) {
    const uint64_t originBit = 1ULL << chainPath[0];
    const uint64_t curBit = 1ULL << chainPath[chainLen];
    const bool moverKing = (kings & originBit) != 0;
    if (b.side == WHITE) {
      whitePieces = (whitePieces & ~originBit) | curBit;
      blackPieces &= ~chainCaptured;
    } else {
      blackPieces = (blackPieces & ~originBit) | curBit;
      whitePieces &= ~chainCaptured;
    }
    if (moverKing) kings = (kings & ~originBit) | curBit;
    kings &= ~chainCaptured;
  }

  const bool twoPlayers = game.mode() == CheckersGame::Mode::TwoPlayers;
  for (int square = 0; square < 64; ++square) {
    const auto rect = squareRect(square);
    if (checkers::Board::isDark(square)) target.bitmap(rect, HATCH_BITMAP, fui::BitmapMode::Tile, ink);
    const uint64_t bit = 1ULL << square;
    const bool isWhite = (whitePieces & bit) != 0;
    const bool isBlack = (blackPieces & bit) != 0;
    if (!isWhite && !isBlack) continue;
    drawPiece(target, rect, isWhite, (kings & bit) != 0, twoPlayers && isBlack);
  }
  target.stroke(board.inset(fui::Insets{-2, -2, -2, -2}), ink, 2);

  if (selected >= 0 && humanToMove() && !thinking.load()) {
    const int dot = std::max(10, size / 4);
    constexpr int HALO = 4;  // paper ring keeps the dot readable on hatched squares
    for (uint64_t targets = nextTargets(); targets; targets &= targets - 1) {
      const auto rect = squareRect(__builtin_ctzll(targets));
      const int cx = rect.x + rect.width / 2;
      const int cy = rect.y + rect.height / 2;
      target.fill(fui::Rect{i16(cx - dot / 2 - HALO), i16(cy - dot / 2 - HALO), i16(dot + 2 * HALO),
                            i16(dot + 2 * HALO)},
                  paper, static_cast<uint8_t>(dot / 2 + HALO));
      target.fill(fui::Rect{i16(cx - dot / 2), i16(cy - dot / 2), i16(dot), i16(dot)}, ink,
                  static_cast<uint8_t>(dot / 2));
    }
    target.stroke(squareRect(selected), ink, 4);
  }
  if (cursor >= 0) target.stroke(squareRect(cursor), ink, 4);
  screen.frame().hit(board, Board, 0, fui::InputTouch);
}

void CheckersActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
  const int gap = screen.theme().spaceMd;
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
      static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height), static_cast<int16_t>(safe.x)});

  // Header actions, as in Chess and Othello.
  fui::HeaderProps header;
  BaseTheme::applyHeaderStatus(renderer, header);
  const auto headerRect = UITheme::getInstance().getHeaderRect(renderer);
  const auto band = BaseTheme::headerBand(
      renderer,
      fui::Rect{i16(headerRect.x), i16(headerRect.y), i16(headerRect.width), i16(headerRect.height)}, header);
  auto newStyle = screen.theme().titleText;
  newStyle.align = fui::TextAlign::Right;
  newStyle.bold = false;  // an action, not a title (brand manual §2b)
  const int newWidth = std::max(88, screen.target().measureText(newStyle.font, tr(STR_CHESS_NEW), newStyle).width + 16);
  const fui::Rect newRect{i16(band.right() - metrics.headerSidePadding - newWidth), i16(band.y + header.titleOffsetY),
                          i16(newWidth), band.height};
  screen.target().text(newRect, tr(STR_CHESS_NEW), newStyle);
  screen.frame().hit(newRect, New, 0, fui::InputTouch);
  if ((chainLen > 0 || game.canUndo(undoPlies())) && !thinking.load()) {
    const int undoWidth =
        std::max(88, screen.target().measureText(newStyle.font, tr(STR_CHESS_UNDO), newStyle).width + 16);
    const fui::Rect undoRect{i16(newRect.x - gap - undoWidth), newRect.y, i16(undoWidth), newRect.height};
    screen.target().text(undoRect, tr(STR_CHESS_UNDO), newStyle);
    screen.frame().hit(undoRect, Undo, 0, fui::InputTouch);
  }

  // Same board geometry as Chess and Othello.
  const auto body = screen.contentRect();
  const int sidePadding = std::max(28, metrics.headerSidePadding);
  const int statusHeight = std::max<int>(44, screen.target().lineHeight(screen.theme().smallText.font) + 8);
  const bool landscape = body.width > body.height;
  constexpr int FRAME = 2;
  const int below = landscape ? 0 : gap + statusHeight;
  const int available = landscape ? std::min<int>(body.height, body.width * 2 / 3) - 2 * FRAME
                                  : std::min<int>(body.width, body.height - below) - 2 * FRAME;
  const int side = std::max(8, available / 8 * 8);
  const int top = landscape ? body.y + std::max(0, (body.height - side - 2 * FRAME) / 2) + FRAME : body.y + FRAME;
  board = fui::Rect{i16(landscape ? body.x + FRAME : body.x + (body.width - side) / 2), i16(top), i16(side),
                    i16(side)};
  drawBoard(screen);

  // Status on the left, remaining pieces with small discs on the right (as in Othello).
  const int panelX = landscape ? board.right() + FRAME + gap : body.x + sidePadding;
  const int panelY = landscape ? board.y : board.bottom() + FRAME + gap;
  const int panelWidth = landscape ? body.right() - panelX - sidePadding : body.width - 2 * sidePadding;
  auto statusStyle = screen.theme().smallText;
  statusStyle.align = fui::TextAlign::Left;
  const auto& b = game.board();
  const int capturedNow = __builtin_popcountll(chainCaptured);
  const int whiteRem = b.count(WHITE) - (chainLen > 0 && b.side == BLACK ? capturedNow : 0);
  const int blackRem = b.count(BLACK) - (chainLen > 0 && b.side == WHITE ? capturedNow : 0);
  char whiteCount[4], blackCount[4];
  snprintf(whiteCount, sizeof(whiteCount), "%d", whiteRem);
  snprintf(blackCount, sizeof(blackCount), "%d", blackRem);
  const int numberWidth = screen.target().measureText(statusStyle.font, "12", statusStyle).width + 4;
  const int disc = std::min(28, statusHeight - 16);
  const int scoreWidth = 2 * (disc + 8 + numberWidth) + gap;
  const bool stacked = landscape;
  screen.target().text(
      fui::Rect{i16(panelX), i16(panelY), i16(stacked ? panelWidth : panelWidth - scoreWidth - gap), i16(statusHeight)},
      statusText(), statusStyle);
  int x = stacked ? panelX : panelX + panelWidth - scoreWidth;
  const int y = stacked ? panelY + statusHeight : panelY;
  const auto ink = fui::Paint::solid(fui::Color::Black);
  for (int color = 0; color < 2; ++color) {
    const fui::Rect d{i16(x), i16(y + (statusHeight - disc) / 2), i16(disc), i16(disc)};
    screen.target().fill(d, ink, static_cast<uint8_t>(disc / 2));
    if (color == WHITE) {
      const fui::Rect inner = d.inset(fui::Insets{2, 2, 2, 2});
      screen.target().fill(inner, fui::Paint::solid(fui::Color::White), static_cast<uint8_t>(inner.width / 2));
    }
    x += disc + 8;
    screen.target().text(fui::Rect{i16(x), i16(y), i16(numberWidth), i16(statusHeight)},
                         color == WHITE ? whiteCount : blackCount, statusStyle);
    x += numberWidth + gap;
  }
}
