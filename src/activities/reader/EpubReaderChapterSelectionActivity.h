#pragma once
#include <Epub.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"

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
  // progress is not a row: drawReadingGrid() sets it above the first page.
  struct InfoRow {
    std::string label;
    std::string subtitle;
    const char* heading = nullptr;
    bool gapBefore = false;
    bool bold = false;
    uint8_t maxLines = 1;
  };
  std::string chapterTitle;
  void drawReadingGrid(UiScreen& screen);
  std::vector<InfoRow> info;
  int infoRows = 0;
  void buildInfoRows();
  GfxRenderer::Orientation savedOrientation = GfxRenderer::Orientation::Portrait;
  int listCount() const override { return epub ? infoRows + epub->getTocItemsCount() : 0; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  // Back cancels with a result; a missing epub swallows everything past Back.
  bool handleButtons() override;
  // One row less than a page: the last full row stays on top, so a swipe
  // shows where the text continues from.
  int swipeRows(const int pageRows) const override { return pageRows > 1 ? pageRows - 1 : 1; }
  // Header is drawn inside the safe area (not full-width like the base).
  void drawChrome() override;

 public:
  explicit EpubReaderChapterSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                              const std::shared_ptr<Epub>& epub, int currentTocIndex,
                                              std::optional<BookInfo> bookInfo = std::nullopt);
  void onEnter() override;
  void onExit() override;
};
