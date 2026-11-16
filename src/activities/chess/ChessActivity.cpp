#include "ChessActivity.h"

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
#include <cstring>

#include "ChessPieces.h"
#include "activities/ActivityManager.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/themes/BaseTheme.h"
#include "util/TaskWatchdog.h"

namespace fui = freeink::ui;
using namespace chess;

namespace {
constexpr const char* SAVE_PATH = "/.crosspoint/chess.bin";
constexpr const char* SAVE_TMP = "/.crosspoint/chess.tmp";
// Print-diagram hatching for dark squares: 1 px diagonals every 4 px.
constexpr uint8_t HATCH[] = {0x80, 0x40, 0x20, 0x10};
constexpr fui::BitmapRef HATCH_BITMAP{HATCH, 4, 4, fui::BitmapFormat::BW1, true};
constexpr StrId LEVEL_NAMES[] = {StrId::STR_CHESS_EASY, StrId::STR_CHESS_MEDIUM, StrId::STR_CHESS_HARD};
constexpr Kind PROMOTIONS[] = {Queen, Rook, Bishop, Knight};

uint32_t engineClock() { return millis(); }
void engineYield() {
  resetTaskWatchdogIfSubscribed();
  vTaskDelay(1);
}
bool dark(int square) { return ((square >> 3) + (square & 7)) % 2 == 0; }
}  // namespace

void ChessActivity::onEnter() {
  Activity::onEnter();
  HeaderBackTapTarget::clear();
  resetUi();
  app.setScreen(&ChessActivity::screenTrampoline, this);
  if (!loadGame()) {
    game.start(ChessGame::Mode::OnePlayer, 1);
    markDirty();
  }
  requestUpdate();
}

void ChessActivity::onExit() {
  closeRouting();
  saveGame(true);
  Activity::onExit();
}

void ChessActivity::prepareForSleep() { saveGame(true); }

bool ChessActivity::loadGame() {
  HalFile file;
  if (!Storage.openFileForRead("CHS", SAVE_PATH, file)) return false;
  const bool read =
      file.size() == record.size() && file.read(record.data(), record.size()) == static_cast<int>(record.size());
  file.close();
  if (read && game.decode(record)) return true;
  LOG_ERR("CHS", "Invalid save");
  return false;
}

void ChessActivity::saveGame(const bool force) {
  if (!dirty || (!force && !savePending)) return;
  savePending = false;
  game.encode(record);
  bool ok = Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file;
  if (ok) ok = Storage.openFileForWrite("CHS", SAVE_TMP, file);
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
    LOG_ERR("CHS", "Save failed");
}

void ChessActivity::openPrompt(const Prompt kind) {
  if (!popup) popup = makeUniqueNoThrow<OptionPopup>();
  if (!popup) {
    LOG_ERR("CHS", "OOM: popup");
    return;
  }
  prompt = kind;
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
    case Prompt::Promotion: {
      const char* options[] = {tr(STR_CHESS_QUEEN), tr(STR_CHESS_ROOK), tr(STR_CHESS_BISHOP), tr(STR_CHESS_KNIGHT)};
      popup->show(tr(STR_CHESS_PROMOTE), options, 4, 0, choose);
      break;
    }
    case Prompt::None:
      break;
  }
  app.clearTapFlash();
  requestUpdate();
}

// Runs inside OptionPopup's callback: a follow-up popup opens from loop().
void ChessActivity::onPromptChoice(const Prompt kind, const int choice) {
  prompt = Prompt::None;
  if (choice < 0) return;
  switch (kind) {
    case Prompt::Mode:
      if (choice == 0) {
        nextPrompt = Prompt::Level;
      } else {
        game.start(ChessGame::Mode::TwoPlayers, game.level());
        selected = cursor = -1;
        markDirty();
      }
      break;
    case Prompt::Level:
      game.start(ChessGame::Mode::OnePlayer, static_cast<uint8_t>(choice));
      selected = cursor = -1;
      markDirty();
      break;
    case Prompt::Promotion:
      if (selected >= 0 && promotionTo >= 0) playMove(makeMove(selected, promotionTo, PROMOTIONS[choice]));
      break;
    case Prompt::None:
      break;
  }
}

void ChessActivity::playMove(const Move move) {
  if (!game.play(move)) return;
  selected = cursor = promotionTo = -1;
  markDirty();
}

uint8_t ChessActivity::undoPlies() const {
  return game.mode() == ChessGame::Mode::OnePlayer && game.position().side == chess::White ? 2 : 1;
}

void ChessActivity::undoMove() {
  const uint8_t plies = undoPlies();
  if (!game.canUndo(plies)) return;
  for (uint8_t i = 0; i < plies; ++i) game.undo();
  selected = cursor = promotionTo = -1;
  markDirty();
}

void ChessActivity::tryMove(const int to) {
  if (selected < 0) return;
  const Position& position = game.position();
  const bool promotion = kindOf(position.board[selected]) == Pawn && (to >> 3 == 0 || to >> 3 == 7);
  if (promotion) {
    if (!position.isLegal(makeMove(selected, to, Queen))) return;
    promotionTo = static_cast<int8_t>(to);
    nextPrompt = Prompt::Promotion;
    return;
  }
  playMove(makeMove(selected, to));
}

void ChessActivity::tapSquare(const int square) {
  if (square < 0 || game.over() || game.engineToMove()) return;
  const uint8_t piece = game.position().board[square];
  if (piece && colorOf(piece) == game.position().side) {
    selected = static_cast<int8_t>(square == selected ? -1 : square);
    cursor = -1;
    return;
  }
  if (selected >= 0) {
    const int from = selected;
    tryMove(square);
    if (selected == from && nextPrompt != Prompt::Promotion) selected = -1;  // not a legal target
  }
}

// Focusable squares in board order: movable pieces, or the chosen piece's targets.
int ChessActivity::focusList(int8_t* out) const {
  Move moves[MAX_MOVES];
  const int count = game.over() ? 0 : game.position().legalMoves(moves);
  bool used[64] = {};
  for (int i = 0; i < count; ++i) {
    if (selected < 0)
      used[moveFrom(moves[i])] = true;
    else if (moveFrom(moves[i]) == selected)
      used[moveTo(moves[i])] = true;
  }
  int total = 0;
  for (int rank = 7; rank >= 0; --rank)
    for (int file = 0; file < 8; ++file)
      if (used[rank * 8 + file]) out[total++] = static_cast<int8_t>(rank * 8 + file);
  return total;
}

void ChessActivity::stepCursor(const int direction) {
  int8_t squares[64];
  const int count = focusList(squares);
  if (count == 0) return;
  int index = -1;
  for (int i = 0; i < count; ++i)
    if (squares[i] == cursor) index = i;
  index = index < 0 ? (direction > 0 ? 0 : count - 1) : (index + direction + count) % count;
  cursor = squares[index];
}

void ChessActivity::confirmCursor() {
  if (cursor < 0 || game.over() || game.engineToMove()) return;
  if (selected < 0) {
    selected = cursor;
    cursor = -1;
    stepCursor(1);
    return;
  }
  tryMove(cursor);
}

void ChessActivity::runEngine() {
  auto engine = makeUniqueNoThrow<ChessEngine>();
  if (!engine) {
    LOG_ERR("CHS", "OOM: engine (%u bytes)", static_cast<unsigned>(sizeof(ChessEngine)));
    return;
  }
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
  const Move move = engine->bestMove(game.position(), game.level(), esp_random(), engineClock, engineYield);
  LOG_INF("CHS", "Engine: %u nodes", static_cast<unsigned>(engine->nodes()));
  engine.reset();
  RenderLock lock;
  thinking.store(false);
  playMove(move);
  requestUpdate();
}

void ChessActivity::loop() {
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
    if (selected >= 0) {
      selected = cursor = -1;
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
      } else if (touch.event.action == Board) {
        tapSquare(squareAt(touch.snap.touchX, touch.snap.touchY));
        changed = true;
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavNext)) {
      stepCursor(1);
      changed = true;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavPrevious)) {
      stepCursor(-1);
      changed = true;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      confirmCursor();
      changed = true;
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

void ChessActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer), tr(STR_CHESS));
  renderUi();
  if (popup && popup->isActive()) popup->render(renderer);
  if (++paints >= 20) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    paints = 0;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void ChessActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<ChessActivity*>(user)->buildScreen(screen);
}

fui::Rect ChessActivity::squareRect(const int square) const {
  const int size = board.width / 8;
  return {static_cast<int16_t>(board.x + (square & 7) * size),
          static_cast<int16_t>(board.y + (7 - (square >> 3)) * size), static_cast<int16_t>(size),
          static_cast<int16_t>(size)};
}

int ChessActivity::squareAt(int x, int y) const {
  x -= board.x;
  y -= board.y;
  if (board.width <= 0 || x < 0 || y < 0 || x >= board.width || y >= board.height) return -1;
  return (7 - y * 8 / board.height) * 8 + x * 8 / board.width;
}

const char* ChessActivity::statusText() const {
  const bool white = game.position().side == chess::White;
  switch (game.status()) {
    case ChessGame::Status::Checkmate:
      return white ? tr(STR_CHESS_BLACK_WINS) : tr(STR_CHESS_WHITE_WINS);
    case ChessGame::Status::Stalemate:
      return tr(STR_CHESS_STALEMATE);
    case ChessGame::Status::FiftyMoves:
    case ChessGame::Status::Repetition:
    case ChessGame::Status::Material:
      return tr(STR_CHESS_DRAW);
    case ChessGame::Status::Playing:
      break;
  }
  if (saveFailed.load()) return tr(STR_CHESS_SAVE_FAILED);
  if (thinking.load()) return tr(STR_CHESS_THINKING);
  if (game.inCheck()) return tr(STR_CHESS_CHECK);
  if (game.mode() == ChessGame::Mode::OnePlayer) return tr(STR_CHESS_YOUR_MOVE);
  return white ? tr(STR_CHESS_WHITE_TO_MOVE) : tr(STR_CHESS_BLACK_TO_MOVE);
}

void ChessActivity::drawBoard(UiScreen& screen) {
  auto& target = screen.target();
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const auto paper = fui::Paint::solid(fui::Color::White);
  const Position& position = game.position();
  const int size = board.width / 8;
  for (int square = 0; square < 64; ++square) {
    const auto rect = squareRect(square);
    if (dark(square)) target.bitmap(rect, HATCH_BITMAP, fui::BitmapMode::Tile, ink);
    const uint8_t piece = position.board[square];
    if (!piece) continue;
    const int index = colorOf(piece) * 6 + kindOf(piece) - 1;
    const auto mode = size >= chess_pieces::SIZE ? fui::BitmapMode::Center : fui::BitmapMode::Contain;
    // Face-to-face play turns Black's pieces towards the far player.
    const auto rotation = game.mode() == ChessGame::Mode::TwoPlayers && colorOf(piece) == chess::Black
                              ? fui::Rotation::R180
                              : fui::Rotation::None;
    const fui::BitmapRef shape{chess_pieces::SHAPE[index], chess_pieces::SIZE, chess_pieces::SIZE,
                               fui::BitmapFormat::BW1, true};
    const fui::BitmapRef pieceInk{chess_pieces::INK[index], chess_pieces::SIZE, chess_pieces::SIZE,
                                  fui::BitmapFormat::BW1, true};
    target.bitmap(rect, shape, mode, paper, rotation);
    target.bitmap(rect, pieceInk, mode, ink, rotation);
  }
  target.stroke(board.inset(fui::Insets{-2, -2, -2, -2}), ink, 2);

  if (selected >= 0) {
    Move moves[MAX_MOVES];
    const int count = position.legalMoves(moves);
    const int dot = std::max(10, size / 4);
    constexpr int HALO = 4;  // paper ring keeps the dot readable on hatched squares
    for (int i = 0; i < count; ++i) {
      if (moveFrom(moves[i]) != selected || movePromotion(moves[i]) > Queen) continue;
      const auto rect = squareRect(moveTo(moves[i]));
      // Empty targets get a centered dot; captures put it in the corner.
      const bool capture = position.board[moveTo(moves[i])] != 0;
      const int cx = capture ? rect.right() - dot : rect.x + rect.width / 2;
      const int cy = capture ? rect.y + dot : rect.y + rect.height / 2;
      target.fill(fui::Rect{static_cast<int16_t>(cx - dot / 2 - HALO), static_cast<int16_t>(cy - dot / 2 - HALO),
                            static_cast<int16_t>(dot + 2 * HALO), static_cast<int16_t>(dot + 2 * HALO)},
                  paper, static_cast<uint8_t>(dot / 2 + HALO));
      target.fill(fui::Rect{static_cast<int16_t>(cx - dot / 2), static_cast<int16_t>(cy - dot / 2),
                            static_cast<int16_t>(dot), static_cast<int16_t>(dot)},
                  ink, static_cast<uint8_t>(dot / 2));
    }
    target.stroke(squareRect(selected), ink, 4);
  }
  if (cursor >= 0) target.stroke(squareRect(cursor), ink, 4);
  screen.frame().hit(board, Board, 0, fui::InputTouch);
}

void ChessActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
  const int gap = screen.theme().spaceMd;
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
      static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height), static_cast<int16_t>(safe.x)});

  // Header action, aligned with the Sudoku New action.
  fui::HeaderProps header;
  BaseTheme::applyHeaderStatus(renderer, header);
  const auto headerRect = UITheme::getInstance().getHeaderRect(renderer);
  const auto band =
      BaseTheme::headerBand(renderer,
                            fui::Rect{static_cast<int16_t>(headerRect.x), static_cast<int16_t>(headerRect.y),
                                      static_cast<int16_t>(headerRect.width), static_cast<int16_t>(headerRect.height)},
                            header);
  auto newStyle = screen.theme().titleText;
  newStyle.align = fui::TextAlign::Right;
  newStyle.bold = false;  // an action, not a title (brand manual §2b)
  const int newWidth = std::max(88, screen.target().measureText(newStyle.font, tr(STR_CHESS_NEW), newStyle).width + 16);
  const fui::Rect newRect{static_cast<int16_t>(band.right() - metrics.headerSidePadding - newWidth),
                          static_cast<int16_t>(band.y + header.titleOffsetY), static_cast<int16_t>(newWidth),
                          band.height};
  screen.target().text(newRect, tr(STR_CHESS_NEW), newStyle);
  screen.frame().hit(newRect, New, 0, fui::InputTouch);
  if (game.canUndo(undoPlies()) && !thinking.load()) {
    const int undoWidth =
        std::max(88, screen.target().measureText(newStyle.font, tr(STR_CHESS_UNDO), newStyle).width + 16);
    const fui::Rect undoRect{static_cast<int16_t>(newRect.x - gap - undoWidth), newRect.y,
                             static_cast<int16_t>(undoWidth), newRect.height};
    screen.target().text(undoRect, tr(STR_CHESS_UNDO), newStyle);
    screen.frame().hit(undoRect, Undo, 0, fui::InputTouch);
  }

  // The board takes all the width it can (its 2 px frame sits outside the
  // squares) and starts at the body top, where Sudoku puts its grid. The
  // status text keeps the usual side margin.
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
  board = fui::Rect{static_cast<int16_t>(landscape ? body.x + FRAME : body.x + (body.width - side) / 2),
                    static_cast<int16_t>(top), static_cast<int16_t>(side), static_cast<int16_t>(side)};
  drawBoard(screen);

  const int panelX = landscape ? board.right() + FRAME + gap : body.x + sidePadding;
  const int panelY = landscape ? board.y : board.bottom() + FRAME + gap;
  const int panelWidth = landscape ? body.right() - panelX - sidePadding : body.width - 2 * sidePadding;
  auto statusStyle = screen.theme().smallText;
  statusStyle.align = fui::TextAlign::Left;
  char last[Position::NOTATION_BYTES];
  snprintf(last, sizeof(last), "%s", game.lastNotation());
  constexpr char ENGLISH_PIECES[] = "KQRBN";
  const char* letters = tr(STR_CHESS_NOTATION_PIECES);
  for (char* ch = last; *ch; ++ch) {
    const char* piece = strchr(ENGLISH_PIECES, *ch);
    if (piece) *ch = letters[piece - ENGLISH_PIECES];
  }
  auto lastStyle = statusStyle;
  lastStyle.align = fui::TextAlign::Right;
  const int lastWidth = screen.target().measureText(lastStyle.font, last, lastStyle).width + 8;
  const bool stacked = landscape;
  screen.target().text(fui::Rect{static_cast<int16_t>(panelX), static_cast<int16_t>(panelY),
                                 static_cast<int16_t>(stacked ? panelWidth : panelWidth - lastWidth - gap),
                                 static_cast<int16_t>(statusHeight)},
                       statusText(), statusStyle);
  if (stacked) lastStyle.align = fui::TextAlign::Left;
  screen.target().text(
      fui::Rect{static_cast<int16_t>(stacked ? panelX : panelX + panelWidth - lastWidth),
                static_cast<int16_t>(stacked ? panelY + statusHeight : panelY),
                static_cast<int16_t>(stacked ? panelWidth : lastWidth), static_cast<int16_t>(statusHeight)},
      last, lastStyle);
}
