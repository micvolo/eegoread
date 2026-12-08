#pragma once
#include <Epub.h>

#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "components/themes/BaseTheme.h"

class EpubReaderChapterSelectionActivity final : public UiListActivity {
 public:
  struct BookInfo {
    int currentPage;
    int chapterPages;
    int bookPage;
    int estimatedBookPages;
    int progressPercent;
  };

 private:
  std::optional<BookInfo> bookInfo;
  std::shared_ptr<Epub> epub;
  int currentTocIndex = 0;

  // Windowed row buffers: TOC entries are SD-backed (BookMetadataCache LUT
  // reads), so only the rows around the viewport are materialized. A
  // several-hundred-entry TOC (547 in a large collection) built up front cost
  // ~60KB of labels + ListItems — starving the CJK glyph arena into
  // SD-per-repaint — for rows that were never drawn. The window follows
  // nav.top via itemsWindowFirst (see fui::ListProps); refreshing it also
  // batch-prewarms the window's fallback glyphs, so each page of the list
  // pays one bounded SD pass and repaints stay RAM-only.
  static constexpr int TOC_WINDOW = 24;
  std::string windowLabels[TOC_WINDOW];
  freeink::ui::ListItem windowItems[TOC_WINDOW];
  int windowStart = -1;
  int windowCount = 0;
  void refreshTocWindow(int start);

  // Rows above the chapters: the book, the author, recommendations. Reading
  // progress is not a row: drawReadingGrid() opens the sheet above them.
  struct InfoRow {
    std::string label;
    std::string subtitle;
    const char* heading = nullptr;
    bool gapBefore = false;
    bool bold = false;
    uint8_t maxLines = 1;
  };
  std::string chapterTitle;
  int drawReadingGrid(UiScreen& screen, int16_t top);
  std::vector<InfoRow> info;
  int infoRows = 0;
  void buildInfoRows();
  GfxRenderer::Orientation savedOrientation = GfxRenderer::Orientation::Portrait;

  // The page is one tall sheet scrolled by pixels: the reading grid, the
  // notes and the chapters move together, clipped at the screen's bottom
  // edge, and the bar measures pixels, not rows. Row tops are measured once
  // (chapters share one height, so only the notes are measured one by one).
  struct Layout {
    bool ready = false;
    int gridHeight = 0;       // reading grid plus its gap; 0 without one
    std::vector<int> starts;  // per info row + the first chapter: top of its content
    int tocSecond = 0;        // top of the second chapter
    int tocStride = 0;        // chapter row plus gap
    int rowHeights = 0;       // chapter row height (tap threshold)
    int total = 0;            // height of the whole sheet
  } layout;
  int scrollY = 0;
  Rect headerRect() const;
  int viewportHeight = 0;  // set by the render task, read by input
  int firstTappable = 0;   // rows cut above the viewport do not take taps
  std::atomic<int> pendingScroll{0};
  std::atomic<int> publishedScrollY{0};
  std::atomic<int> maxScrollY{0};
  void measureLayout(UiScreen& screen, const freeink::ui::ListProps& props, int16_t width);
  int rowStart(int index) const;
  int rowAt(int y) const;

  int listCount() const override { return epub ? infoRows + epub->getTocItemsCount() : 0; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  // Back cancels with a result; a missing epub swallows everything past Back.
  bool handleButtons() override;
  // Swipes and page keys move the sheet by half a screen.
  bool handleCustomInput() override;
  // Header is drawn inside the safe area (not full-width like the base).
  void drawChrome() override;

 public:
  explicit EpubReaderChapterSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                              const std::shared_ptr<Epub>& epub, int currentTocIndex,
                                              std::optional<BookInfo> bookInfo = std::nullopt);
  void onEnter() override;
  void onExit() override;
};
