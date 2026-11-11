#include "SudokuActivity.h"

#include <Arduino.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <esp_random.h>

#include <algorithm>

#include "SudokuLayout.h"
#include "activities/ActivityManager.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/HeaderBackTapTarget.h"

namespace fui = freeink::ui;
namespace {
constexpr const char* SAVE_PATHS[] = {"/.crosspoint/sudoku.bin", "/.crosspoint/sudoku.bak"};
// Tiny 5x7 pencil digits fit three-by-three even in landscape cells.
constexpr uint8_t NOTE_DIGITS[9][7] = {
    {4, 12, 4, 4, 4, 4, 14},  {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2}, {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},   {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}};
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
  focus = game.selected();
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
void SudokuActivity::freshGame() {
  uint32_t seed = esp_random() ^ micros();
  if (seed == game.seed()) seed ^= 0x9e3779b9u;
  game.generate(seed);
  focus = game.selected();
  dirty = true;
}
void SudokuActivity::requestNewGame() {
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_SUDOKU_NEW),
                                                              tr(STR_SUDOKU_REPLACE), tr(STR_CANCEL), tr(STR_CONFIRM));
  if (!confirmation) {
    LOG_ERR("SUD", "OOM: new-game confirmation");
    return;
  }
  closeRouting();
  app.clearTapFlash();
  startActivityForResult(std::move(confirmation), [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      RenderLock lock;
      freshGame();
    }
  });
}
void SudokuActivity::moveFocus(const int delta) {
  focus = (focus + delta + 93) % 93;
  if (focus < 81) game.select(focus);
}
void SudokuActivity::activate(const Action action, const int value) {
  switch (action) {
    case Cell:
      if (game.select(value)) focus = value;
      break;
    case Digit:
      focus = 80 + value;
      dirty = game.enter(value) || dirty;
      break;
    case Notes:
      focus = 90;
      game.toggleNotes();
      dirty = true;
      break;
    case Erase:
      focus = 91;
      dirty = game.erase() || dirty;
      break;
    case New:
    case Back:
      break;  // Activity transitions happen after releasing RenderLock.
  }
}
void SudokuActivity::loop() {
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
    const auto touch = routeTouch(mappedInput);
    if (touch) {
      action = static_cast<Action>(touch.event.action);
      value = touch.event.value;
      if (action == Cell) {
        value = sudokuCellAt(grid, touch.snap.touchX, touch.snap.touchY);
      }
      changed = true;
    }
    buttons.onNext([this, &changed] {
      moveFocus(1);
      changed = true;
    });
    buttons.onPrevious([this, &changed] {
      moveFocus(-1);
      changed = true;
    });
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      changed = true;
      if (focus < 81) {
        action = Cell;
        value = focus;
      } else if (focus < 90) {
        action = Digit;
        value = focus - 80;
      } else if (focus == 90)
        action = Notes;
      else if (focus == 91)
        action = Erase;
      else
        action = New;
    }
    if (changed && action != New && action != Back) activate(action, value);
  }
  if (changed) {
    if (action == Back) {
      activityManager.goHome();
      return;
    }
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
  renderUi();
  if (++paints >= 20) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    paints = 0;
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
void SudokuActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<SudokuActivity*>(user)->buildScreen(screen);
}
void SudokuActivity::drawButton(UiScreen& screen, fui::Rect rect, const char* text, const Action action,
                                const int value, const bool active, const bool focused) {
  auto style = screen.theme().smallText;
  style.align = fui::TextAlign::Center;
  style.bold = active;
  screen.target().text(rect, text, style);
  if (active)
    screen.target().fill(fui::Rect{static_cast<int16_t>(rect.x + 8), static_cast<int16_t>(rect.bottom() - 4),
                                   static_cast<int16_t>(rect.width - 16), 2},
                         fui::Paint::solid(fui::Color::Black));
  if (focused) screen.target().stroke(rect.inset(fui::Insets{4, 4, 4, 4}), fui::Paint::solid(fui::Color::Black), 1);
  screen.frame().hit(rect, action, static_cast<int16_t>(value), fui::InputTouch);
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
      if (game.conflicts(i))
        target.fill(fui::Rect{static_cast<int16_t>(x + 7), static_cast<int16_t>(y + cell - 8),
                              static_cast<int16_t>(cell - 14), 2},
                    ink);
    } else {
      const int slot = (cell - 8) / 3;
      const int scale = std::max(1, std::min(slot / 5, slot / 7));
      for (int digit = 0; digit < 9; ++digit) {
        if (!(game.notes(i) & (1u << digit))) continue;
        const int nx = x + 4 + digit % 3 * slot + (slot - 5 * scale) / 2;
        const int ny = y + 4 + digit / 3 * slot + (slot - 7 * scale) / 2;
        for (int row = 0; row < 7; ++row)
          for (int col = 0; col < 5; ++col) {
            if (NOTE_DIGITS[digit][row] & (1u << (4 - col)))
              target.fill(fui::Rect{static_cast<int16_t>(nx + col * scale), static_cast<int16_t>(ny + row * scale),
                                    static_cast<int16_t>(scale), static_cast<int16_t>(scale)},
                          ink);
          }
      }
    }
    if (i == game.selected())
      target.stroke(fui::Rect{static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 2), static_cast<int16_t>(cell - 4),
                              static_cast<int16_t>(cell - 4)},
                    ink, 2);
  }
  for (int line = 0; line <= 9; ++line) {
    const int width = line % 3 == 0 ? 2 : 1;
    const int offset = std::min(line * cell, grid.width - width);
    target.fill(fui::Rect{static_cast<int16_t>(grid.x + offset), grid.y, static_cast<int16_t>(width), grid.height},
                ink);
    target.fill(fui::Rect{grid.x, static_cast<int16_t>(grid.y + offset), grid.width, static_cast<int16_t>(width)}, ink);
  }
  screen.frame().hit(grid, Cell, 0, fui::InputTouch);
}
void SudokuActivity::buildScreen(UiScreen& screen) {
  const int gap = screen.theme().spaceMd;
  const int controlHeight = std::max<int>(44, screen.target().lineHeight(screen.theme().bodyText.font) + 8);
  const auto header = screen.takeTop(static_cast<int16_t>(controlHeight));
  const int newWidth = std::max<int>(
      88,
      screen.target().measureText(screen.theme().smallText.font, tr(STR_SUDOKU_NEW), screen.theme().smallText).width +
          16);
  drawButton(screen, fui::Rect{header.x, header.y, 44, header.height}, "\xe2\x80\xb9", Back);
  auto titleStyle = screen.theme().bodyText;
  titleStyle.bold = true;
  titleStyle.align = fui::TextAlign::Center;
  screen.target().text(fui::Rect{static_cast<int16_t>(header.x + 44), header.y,
                                 static_cast<int16_t>(header.width - 44 - newWidth), header.height},
                       tr(STR_SUDOKU), titleStyle);
  drawButton(screen,
             fui::Rect{static_cast<int16_t>(header.right() - newWidth), header.y, static_cast<int16_t>(newWidth),
                       header.height},
             tr(STR_SUDOKU_NEW), New, 0, focus == 92);
  screen.spacer(gap);
  const auto body = screen.contentRect();
  const int statusHeight = screen.target().lineHeight(screen.theme().smallText.font);
  const auto layout = sudokuLayout(body, controlHeight, statusHeight, gap);
  const bool landscape = layout.landscape;
  grid = layout.grid;
  drawGrid(screen);
  const int panelX = layout.panel.x, panelY = layout.panel.y, panelWidth = layout.panel.width;
  const char* status = game.complete()    ? tr(STR_SUDOKU_COMPLETE)
                       : game.notesMode() ? tr(STR_SUDOKU_NOTES)
                                          : tr(STR_SUDOKU_EXPERT);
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
  statusStyle.align = fui::TextAlign::Center;
  screen.target().text(fui::Rect{static_cast<int16_t>(panelX), static_cast<int16_t>(panelY),
                                 static_cast<int16_t>(panelWidth), static_cast<int16_t>(statusHeight)},
                       status, statusStyle);
  const int keysY = layout.keysY;
  char text[2] = {0, 0};
  for (int i = 0; i < 9; ++i) {
    const int columns = landscape ? 3 : 9;
    const int column = i % columns, row = i / columns;
    const int x = panelX + panelWidth * column / columns;
    const int right = panelX + panelWidth * (column + 1) / columns;
    text[0] = static_cast<char>('1' + i);
    drawButton(screen,
               fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(keysY + row * controlHeight),
                         static_cast<int16_t>(right - x), static_cast<int16_t>(controlHeight)},
               text, Digit, i + 1, focus == i + 81);
  }
  const int toolsY = layout.toolsY;
  const int half = panelWidth / 2;
  drawButton(screen,
             fui::Rect{static_cast<int16_t>(panelX), static_cast<int16_t>(toolsY), static_cast<int16_t>(half),
                       static_cast<int16_t>(controlHeight)},
             tr(STR_SUDOKU_NOTES), Notes, 0, game.notesMode(), focus == 90);
  drawButton(screen,
             fui::Rect{static_cast<int16_t>(panelX + half), static_cast<int16_t>(toolsY),
                       static_cast<int16_t>(panelWidth - half), static_cast<int16_t>(controlHeight)},
             tr(STR_SUDOKU_ERASE), Erase, 0, focus == 91);
}
