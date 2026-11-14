#include "OthelloActivity.h"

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
constexpr othello::Color BLACK = othello::Black;
constexpr othello::Color WHITE = othello::White;

namespace {
constexpr const char* SAVE_PATH = "/.crosspoint/othello.bin";
constexpr const char* SAVE_TMP = "/.crosspoint/othello.tmp";
constexpr StrId LEVEL_NAMES[] = {StrId::STR_CHESS_EASY, StrId::STR_CHESS_MEDIUM, StrId::STR_CHESS_HARD};

uint32_t engineClock() { return millis(); }
void engineYield() {
  resetTaskWatchdogIfSubscribed();
  vTaskDelay(1);
}
int16_t i16(const int value) { return static_cast<int16_t>(value); }
}  // namespace

void OthelloActivity::onEnter() {
  Activity::onEnter();
  HeaderBackTapTarget::clear();
  resetUi();
  app.setScreen(&OthelloActivity::screenTrampoline, this);
  if (!loadGame()) {
    game.start(OthelloGame::Mode::OnePlayer, 1);
    markDirty();
  }
  requestUpdate();
}

void OthelloActivity::onExit() {
  closeRouting();
  saveGame(true);
  Activity::onExit();
}

void OthelloActivity::prepareForSleep() { saveGame(true); }

bool OthelloActivity::loadGame() {
  HalFile file;
  if (!Storage.openFileForRead("OTH", SAVE_PATH, file)) return false;
  const bool read =
      file.size() == record.size() && file.read(record.data(), record.size()) == static_cast<int>(record.size());
  file.close();
  if (read && game.decode(record)) return true;
  LOG_ERR("OTH", "Invalid save");
  return false;
}

void OthelloActivity::saveGame(const bool force) {
  if (!dirty || (!force && !savePending)) return;
  savePending = false;
  game.encode(record);
  bool ok = Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file;
  if (ok) ok = Storage.openFileForWrite("OTH", SAVE_TMP, file);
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
    LOG_ERR("OTH", "Save failed");
}

void OthelloActivity::openPrompt(const Prompt kind) {
  if (!popup) popup = makeUniqueNoThrow<OptionPopup>();
  if (!popup) {
    LOG_ERR("OTH", "OOM: popup");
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
void OthelloActivity::onPromptChoice(const Prompt kind, const int choice) {
  if (choice < 0) return;
  if (kind == Prompt::Mode && choice == 0) {
    nextPrompt = Prompt::Level;
    return;
  }
  if (kind == Prompt::Mode)
    game.start(OthelloGame::Mode::TwoPlayers, game.level());
  else
    game.start(OthelloGame::Mode::OnePlayer, static_cast<uint8_t>(choice));
  cursor = -1;
  markDirty();
}

void OthelloActivity::playMove(const int square) {
  if (!game.play(square)) return;
  cursor = -1;
  markDirty();
}

// Steps through the legal squares in reading order.
void OthelloActivity::stepCursor(const int direction) {
  if (!humanToMove()) return;
  const uint64_t moves = game.board().legalMoves();
  int8_t squares[64];
  int count = 0;
  for (int rank = 7; rank >= 0; --rank)
    for (int file = 0; file < 8; ++file)
      if (moves & (1ULL << (rank * 8 + file))) squares[count++] = static_cast<int8_t>(rank * 8 + file);
  if (count == 0) return;
  int index = -1;
  for (int i = 0; i < count; ++i)
    if (squares[i] == cursor) index = i;
  index = index < 0 ? (direction > 0 ? 0 : count - 1) : (index + direction + count) % count;
  cursor = squares[index];
}

void OthelloActivity::runEngine() {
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
  const int move = othello::bestMove(game.board(), game.level(), esp_random(), engineClock, engineYield);
  RenderLock lock;
  thinking.store(false);
  playMove(move);
  requestUpdate();
}

void OthelloActivity::loop() {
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
    if (cursor >= 0) {
      cursor = -1;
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
        game.undo();
        cursor = -1;
        markDirty();
        changed = true;
      } else if (touch.event.action == Board && humanToMove()) {
        playMove(squareAt(touch.snap.touchX, touch.snap.touchY));
        changed = true;
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavNext)) {
      stepCursor(1);
      changed = true;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::NavPrevious)) {
      stepCursor(-1);
      changed = true;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      if (cursor >= 0 && humanToMove()) playMove(cursor);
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

void OthelloActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer), tr(STR_OTHELLO));
  renderUi();
  if (popup && popup->isActive()) popup->render(renderer);
  if (++paints >= 20) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    paints = 0;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void OthelloActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<OthelloActivity*>(user)->buildScreen(screen);
}

fui::Rect OthelloActivity::squareRect(const int square) const {
  const int size = board.width / 8;
  return {i16(board.x + (square & 7) * size), i16(board.y + (7 - (square >> 3)) * size), i16(size), i16(size)};
}

int OthelloActivity::squareAt(int x, int y) const {
  x -= board.x;
  y -= board.y;
  if (board.width <= 0 || x < 0 || y < 0 || x >= board.width || y >= board.height) return -1;
  return (7 - y * 8 / board.height) * 8 + x * 8 / board.width;
}

const char* OthelloActivity::statusText() const {
  const auto& b = game.board();
  if (game.over()) {
    const int black = b.count(BLACK), white = b.count(WHITE);
    return black > white ? tr(STR_OTHELLO_BLACK_WINS) : white > black ? tr(STR_OTHELLO_WHITE_WINS)
                                                                       : tr(STR_OTHELLO_DRAW);
  }
  if (saveFailed.load()) return tr(STR_CHESS_SAVE_FAILED);
  if (thinking.load()) return tr(STR_CHESS_THINKING);
  // The side to move moved last too: the other side had to pass.
  if (game.passed()) return b.side == BLACK ? tr(STR_OTHELLO_WHITE_PASSES) : tr(STR_OTHELLO_BLACK_PASSES);
  if (game.mode() == OthelloGame::Mode::OnePlayer) return tr(STR_CHESS_YOUR_MOVE);
  return b.side == BLACK ? tr(STR_CHESS_BLACK_TO_MOVE) : tr(STR_CHESS_WHITE_TO_MOVE);
}

void OthelloActivity::drawBoard(UiScreen& screen) {
  auto& target = screen.target();
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const auto paper = fui::Paint::solid(fui::Color::White);
  const auto& b = game.board();
  const int size = board.width / 8;

  // Grid lines and the four classic star points.
  for (int i = 1; i < 8; ++i) {
    target.line({i16(board.x + i * size), board.y}, {i16(board.x + i * size), i16(board.bottom())}, 1, ink);
    target.line({board.x, i16(board.y + i * size)}, {i16(board.right()), i16(board.y + i * size)}, 1, ink);
  }
  const int star = std::max(6, size / 10);
  for (const int corner : {2 * 8 + 2, 2 * 8 + 6, 6 * 8 + 2, 6 * 8 + 6}) {
    const auto r = squareRect(corner);  // top-left corner of these squares
    target.fill(fui::Rect{i16(r.x - star / 2), i16(r.bottom() - star / 2), i16(star), i16(star)}, ink,
                static_cast<uint8_t>(star / 2));
  }

  const int disc = size - std::max(8, size / 7);
  const uint8_t radius = static_cast<uint8_t>(std::min(255, disc / 2));
  const int8_t last = game.lastMove();
  for (int square = 0; square < 64; ++square) {
    const uint64_t bit = 1ULL << square;
    const bool black = b.discs[BLACK] & bit, white = b.discs[WHITE] & bit;
    if (!black && !white) continue;
    const auto r = squareRect(square);
    const fui::Rect d{i16(r.x + (size - disc) / 2), i16(r.y + (size - disc) / 2), i16(disc), i16(disc)};
    if (black) {
      target.fill(d, ink, radius);
    } else {
      target.fill(d, paper, radius);
      target.stroke(d, ink, 3, radius);
    }
    // The last move carries a small contrasting mark.
    if (square == last) {
      const int mark = std::max(8, disc / 5);
      target.fill(fui::Rect{i16(d.x + (disc - mark) / 2), i16(d.y + (disc - mark) / 2), i16(mark), i16(mark)},
                  black ? paper : ink, static_cast<uint8_t>(mark / 2));
    }
  }

  // Legal moves for the human get a small dot.
  if (humanToMove() && !thinking.load()) {
    const int dot = std::max(8, size / 6);
    for (uint64_t moves = b.legalMoves(); moves; moves &= moves - 1) {
      const auto r = squareRect(__builtin_ctzll(moves));
      const fui::Rect d{i16(r.x + (size - dot) / 2), i16(r.y + (size - dot) / 2), i16(dot), i16(dot)};
      if (b.side == BLACK)
        target.fill(d, ink, static_cast<uint8_t>(dot / 2));
      else
        target.stroke(d, ink, 2, static_cast<uint8_t>(dot / 2));
    }
  }
  target.stroke(board.inset(fui::Insets{-2, -2, -2, -2}), ink, 2);
  if (cursor >= 0) target.stroke(squareRect(cursor), ink, 4);
  screen.frame().hit(board, Board, 0, fui::InputTouch);
}

void OthelloActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
  const int gap = screen.theme().spaceMd;
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
      static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height), static_cast<int16_t>(safe.x)});

  // Header actions, as in Chess.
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
  if (game.canUndo() && !thinking.load()) {
    const int undoWidth =
        std::max(88, screen.target().measureText(newStyle.font, tr(STR_CHESS_UNDO), newStyle).width + 16);
    const fui::Rect undoRect{i16(newRect.x - gap - undoWidth), newRect.y, i16(undoWidth), newRect.height};
    screen.target().text(undoRect, tr(STR_CHESS_UNDO), newStyle);
    screen.frame().hit(undoRect, Undo, 0, fui::InputTouch);
  }

  // Same board geometry as Chess.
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

  // Status on the left, score with small discs on the right.
  const int panelX = landscape ? board.right() + FRAME + gap : body.x + sidePadding;
  const int panelY = landscape ? board.y : board.bottom() + FRAME + gap;
  const int panelWidth = landscape ? body.right() - panelX - sidePadding : body.width - 2 * sidePadding;
  auto statusStyle = screen.theme().smallText;
  statusStyle.align = fui::TextAlign::Left;
  const auto& b = game.board();
  char blackCount[4], whiteCount[4];
  snprintf(blackCount, sizeof(blackCount), "%d", b.count(BLACK));
  snprintf(whiteCount, sizeof(whiteCount), "%d", b.count(WHITE));
  const int numberWidth = screen.target().measureText(statusStyle.font, "64", statusStyle).width + 4;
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
                         color == BLACK ? blackCount : whiteCount, statusStyle);
    x += numberWidth + gap;
  }
}
