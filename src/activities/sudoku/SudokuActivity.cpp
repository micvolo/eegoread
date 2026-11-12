#include "SudokuActivity.h"

#include <Arduino.h>
#include <EegoreadSettings.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <esp_random.h>

#include <algorithm>

#include "SudokuLayout.h"
#include "activities/ActivityManager.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;
namespace {
constexpr const char* SAVE_PATHS[] = {"/.crosspoint/sudoku.bin", "/.crosspoint/sudoku.bak"};
constexpr StrId LEVEL_NAMES[] = {StrId::STR_CHESS_EASY, StrId::STR_CHESS_MEDIUM, StrId::STR_CHESS_HARD,
                                 StrId::STR_CHESS_EXPERT};
}  // namespace

void SudokuActivity::onEnter() {
  Activity::onEnter();
  HeaderBackTapTarget::clear();
  resetUi();
  app.setScreen(&SudokuActivity::screenTrampoline, this);
  for (int slot = 0; slot < 2; ++slot) {
    uint32_t revision = 0;
    if (readRecord(slot, revision) && saveSlots.consider(slot, revision)) game = loadCandidate;
  }
  if (saveSlots.active() < 0) freshGame();
  LOG_INF("SUD", "Activity state: %u bytes", static_cast<unsigned>(sizeof(*this)));
  requestUpdate();
}
void SudokuActivity::onExit() {
  closeRouting();
  saveGame();
  Activity::onExit();
}
void SudokuActivity::prepareForSleep() { saveGame(); }

bool SudokuActivity::readRecord(const int slot, uint32_t& revision) {
  const char* path = SAVE_PATHS[slot];
  HalFile file;
  if (!Storage.openFileForRead("SUD", path, file)) return false;
  const bool read =
      file.size() == record.size() && file.read(record.data(), record.size()) == static_cast<int>(record.size());
  file.close();
  if (read && loadCandidate.decode(record, &revision)) return true;
  LOG_ERR("SUD", "Invalid save: %s", path);
  return false;
}
void SudokuActivity::saveGame() {
  if (!dirty) return;
  lastSaveAttempt = millis();
  // Only the loop task mutates the model; rendering only reads it. No nested
  // RenderLock here: onExit is already called under the manager's lock.
  const int slot = saveSlots.target();
  const uint32_t nextRevision = saveSlots.nextRevision();
  game.encode(record, nextRevision);
  uint32_t expectedSignature = 0;
  for (int i = 0; i < 4; ++i) expectedSignature |= static_cast<uint32_t>(record[256 + i]) << (i * 8);
  bool ok = Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file;
  if (ok) ok = Storage.openFileForWrite("SUD", SAVE_PATHS[slot], file);
  if (ok) {
    ok = file.write(record.data(), record.size()) == record.size();
    file.flush();
    ok = file.close() && ok;
  }
  uint32_t readRevision = 0;
  if (ok) ok = readRecord(slot, readRevision);
  uint32_t readSignature = 0;
  for (int i = 0; i < 4; ++i) readSignature |= static_cast<uint32_t>(record[256 + i]) << (i * 8);
  if (ok) ok = readRevision == nextRevision && readSignature == expectedSignature;
  // Never truncate the active, verified slot. A failure retries the same inactive slot.
  if (ok) ok = saveSlots.consider(slot, nextRevision);
  saveFailed.store(!ok);
  if (ok)
    dirty = false;
  else
    LOG_ERR("SUD", "Save failed; keeping previous game");
}
void SudokuActivity::freshGame(const SudokuGame::Difficulty difficulty) {
  uint32_t seed = esp_random() ^ micros();
  if (seed == game.seed()) seed ^= 0x9e3779b9u;
  game.generate(seed, difficulty);
  input.clear();
  dirty = true;
}
void SudokuActivity::requestNewGame() {
  RenderLock lock;
  if (!newPopup) newPopup = makeUniqueNoThrow<OptionPopup>();
  if (!newPopup) {
    LOG_ERR("SUD", "OOM: new-game popup");
    return;
  }
  const char* options[] = {I18N.get(LEVEL_NAMES[0]), I18N.get(LEVEL_NAMES[1]), I18N.get(LEVEL_NAMES[2]),
                           I18N.get(LEVEL_NAMES[3])};
  newPopup->show(tr(STR_CHESS_LEVEL), options, 4, static_cast<int>(game.difficulty()), [this](int choice) {
    if (choice >= 0 && choice < 4) freshGame(static_cast<SudokuGame::Difficulty>(choice));
  });
  newPopup->markCurrentChoice();
  app.clearTapFlash();
  requestUpdate();
}

void SudokuActivity::activate(const Action action, const int value) {
  switch (action) {
    case Cell:
      dirty = input.tapCell(game, value) || dirty;
      break;
    case Digit:
      dirty = input.tapDigit(game, value) || dirty;
      break;
    case Notes:
      game.toggleNotes();
      dirty = true;
      break;
    case New:
      break;  // Activity transitions happen after releasing RenderLock.
  }
}
void SudokuActivity::loop() {
  if (newPopup && newPopup->isActive()) {
    RenderLock lock;
    newPopup->handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    activityManager.goHome();
    return;
  }
  Action action = Cell;
  int value = -1;
  bool changed = false;
  {
    RenderLock lock;
    if (!routingReady()) return;
    const auto touch = routeTouch(mappedInput, true);
    app.clearTapFlash();
    if (touch) {
      action = static_cast<Action>(touch.event.action);
      value = touch.event.value;
      if (action == Cell) {
        value = sudokuCellAt(grid, touch.snap.touchX, touch.snap.touchY);
      }
      if (action == Digit && touch.event.longPress) {
        input.holdDigit(value);
        action = Cell;
        value = -1;
      }
      changed = true;
    }
    const auto next = MappedInputManager::Button::NavNext;
    const auto previous = MappedInputManager::Button::NavPrevious;
    if (mappedInput.wasReleased(next)) {
      input.step(1);
      changed = true;
    } else if (mappedInput.wasReleased(previous)) {
      input.step(-1);
      changed = true;
    }
    if (changed && action != New) activate(action, value);
  }
  if (changed) {
    if (action == New) {
      requestNewGame();
      return;
    }
    requestUpdate();
  }
  if (dirty && millis() - lastSaveAttempt >= (saveFailed.load() ? 5000UL : 1000UL)) {
    const bool before = saveFailed.load();
    saveGame();
    if (before != saveFailed.load()) requestUpdate();
  }
}

void SudokuActivity::render(RenderLock&&) {
  renderer.clearScreen();
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer), tr(STR_SUDOKU));
  renderUi();
  if (newPopup && newPopup->isActive()) newPopup->render(renderer);
  if (++paints >= 20) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    paints = 0;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
void SudokuActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<SudokuActivity*>(user)->buildScreen(screen);
}
void SudokuActivity::drawGrid(UiScreen& screen) {
  auto& target = screen.target();
  const auto ink = fui::Paint::solid(fui::Color::Black);
  const int cell = grid.width / 9;
  auto style = screen.theme().bodyText;
  if (target.lineHeight(style.font) > cell - 4) style = screen.theme().smallText;
  if (target.lineHeight(style.font) > cell - 4) style.font = fui::GfxRendererTarget::FONT_LABEL;
  style.align = fui::TextAlign::Center;
  char number[2] = {0, 0};
  for (int i = 0; i < 81; ++i) {
    const int x = grid.x + (i % 9) * cell, y = grid.y + (i / 9) * cell;
    fui::Rect rect{static_cast<int16_t>(x + 4), static_cast<int16_t>(y + 4), static_cast<int16_t>(cell - 8),
                   static_cast<int16_t>(cell - 8)};
    if (game.value(i)) {
      number[0] = static_cast<char>('0' + game.value(i));
      style.bold = game.given(i) != 0;
      target.text(rect, number, style);
      // Conflicts are struck through; underline is reserved for active choices.
      if (game.conflicts(i))
        target.fill(fui::Rect{static_cast<int16_t>(x + 7), static_cast<int16_t>(y + cell / 2 - 1),
                              static_cast<int16_t>(cell - 14), 2},
                    ink);
    } else {
      const int slot = (cell - 10) / 3;
      const int font = uiScaleSpec().bodyFontId;
      const int scale = std::min(128, std::min((slot - 2) * 256 / std::max(1, renderer.getTextHeight(font)),
                                               (slot - 2) * 256 / std::max(1, renderer.getTextWidth(font, "8"))));
      for (int digit = 0; digit < 9; ++digit) {
        if (!(game.notes(i) & (1u << digit))) continue;
        int32_t advance = 0;
        int top = 0;
        const uint32_t cp = '1' + digit;
        if (!renderer.getCodepointMetrics(font, cp, EpdFontFamily::REGULAR, advance, top)) continue;
        const int width = (advance * scale / 256 + 8) / 16;
        const int nx = x + (cell - slot * 3) / 2 + digit % 3 * slot + (slot - width) / 2;
        const int baseline = y + (cell - slot * 3) / 2 + digit / 3 * slot + (slot + top * scale / 256) / 2;
        renderer.drawScaledCodepoint(font, cp, EpdFontFamily::REGULAR, nx, baseline, scale);
      }
    }
  }
  for (int line = 0; line <= 9; ++line) {
    const int width = line % 3 == 0 ? 3 : 1;  // box lines read clearly against cell lines
    const int offset = std::min(line * cell, grid.width - width);
    target.fill(fui::Rect{static_cast<int16_t>(grid.x + offset), grid.y, static_cast<int16_t>(width), grid.height},
                ink);
    target.fill(fui::Rect{grid.x, static_cast<int16_t>(grid.y + offset), grid.width, static_cast<int16_t>(width)}, ink);
  }
  target.stroke(sudokuSelectionRect(grid, game.selected()), ink, 4);
  screen.frame().hit(grid, Cell, 0, fui::InputTouch);
}
void SudokuActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
  const int gap = screen.theme().spaceMd;
  const int controlHeight = std::max<int>(56, screen.target().lineHeight(screen.theme().bodyText.font) + 16);
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
      static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height), static_cast<int16_t>(safe.x)});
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
  const int newWidth =
      std::max(88, screen.target().measureText(newStyle.font, tr(STR_SUDOKU_NEW), newStyle).width + 16);
  const fui::Rect newRect{static_cast<int16_t>(band.right() - metrics.headerSidePadding - newWidth),
                          static_cast<int16_t>(band.y + header.titleOffsetY), static_cast<int16_t>(newWidth),
                          band.height};
  screen.target().text(newRect, tr(STR_SUDOKU_NEW), newStyle);
  screen.frame().hit(newRect, New, 0, fui::InputTouch);
  const auto body = screen.contentRect();
  const int statusHeight = std::max<int>(44, screen.target().lineHeight(screen.theme().smallText.font) + 8);
  const auto layout = sudokuLayout(body, controlHeight, statusHeight, gap);
  const bool landscape = layout.landscape;
  grid = layout.grid;
  drawGrid(screen);
  // Portrait: status and keys share the grid's edges. Landscape keeps the
  // usual right margin beside the side panel.
  const int sidePadding = std::max(28, metrics.headerSidePadding);
  const auto panel =
      landscape ? layout.panel.inset(fui::Insets{0, static_cast<int16_t>(sidePadding), 0, 0}) : layout.panel;
  const int panelX = panel.x, panelY = panel.y, panelWidth = panel.width;
  // Text keeps the usual side margin; only the board and keys go edge to edge.
  const auto statusRow =
      landscape ? panel
                : panel.inset(fui::Insets{0, static_cast<int16_t>(sidePadding), 0, static_cast<int16_t>(sidePadding)});
  const char* status = game.complete() ? tr(STR_SUDOKU_COMPLETE) : I18N.get(LEVEL_NAMES[static_cast<int>(game.difficulty())]);
  if (saveFailed.load())
    status = tr(STR_SUDOKU_SAVE_FAILED);
  else if (!game.complete()) {
    for (int i = 0; i < 81; ++i)
      if (game.conflicts(i)) {
        status = tr(STR_SUDOKU_CONFLICT);
        break;
      }
  }
  auto statusStyle = screen.theme().smallText;
  statusStyle.align = fui::TextAlign::Left;
  auto notesStyle = statusStyle;
  notesStyle.bold = game.notesMode();
  notesStyle.align = fui::TextAlign::Right;
  auto measuredNotes = notesStyle;
  measuredNotes.bold = true;
  const int notesWidth = screen.target().measureText(notesStyle.font, tr(STR_SUDOKU_NOTES), measuredNotes).width + 20;
  screen.target().text(fui::Rect{statusRow.x, static_cast<int16_t>(panelY),
                                 static_cast<int16_t>(std::max(0, statusRow.width - notesWidth - gap)),
                                 static_cast<int16_t>(statusHeight)},
                       status, statusStyle);
  const fui::Rect notesRect{static_cast<int16_t>(statusRow.right() - notesWidth), static_cast<int16_t>(panelY),
                            static_cast<int16_t>(notesWidth), static_cast<int16_t>(statusHeight)};
  screen.target().text(notesRect, tr(STR_SUDOKU_NOTES), notesStyle);
  if (game.notesMode()) fui::drawTextUnderline(screen.target(), notesRect, tr(STR_SUDOKU_NOTES), notesStyle);
  screen.frame().hit(notesRect, Notes, 0, fui::InputTouch);
  const int keysY = layout.keysY;
  char text[2] = {0, 0};
  for (int i = 0; i < 9; ++i) {
    const int columns = landscape ? 3 : 9;
    const int column = i % columns, row = i / columns;
    const int x = panelX + panelWidth * column / columns;
    const int right = panelX + panelWidth * (column + 1) / columns;
    text[0] = static_cast<char>('1' + i);
    const fui::Rect key{static_cast<int16_t>(x), static_cast<int16_t>(keysY + row * layout.keyHeight),
                        static_cast<int16_t>(right - x), static_cast<int16_t>(layout.keyHeight)};
    auto digitStyle = screen.theme().bodyText;
    digitStyle.align = fui::TextAlign::Center;
    digitStyle.bold = input.digit() == i + 1;
    screen.target().text(key, text, digitStyle);
    if (input.digit() == i + 1) fui::drawTextUnderline(screen.target(), key, text, digitStyle);
    screen.frame().hit(key, Digit, i + 1, fui::InputTouch | fui::InputLongPress);
  }
}
