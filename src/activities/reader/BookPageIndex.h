#pragma once

#include <Epub.h>
#include <Epub/ReaderRenderSpec.h>
#include <Epub/Section.h>

#include <cstdint>
#include <memory>
#include <vector>

class GfxRenderer;

// Exact page count of the whole book, laid out while the reader idles.
//
// Every chapter's page count already lives in its section file on the SD
// (written by the same build the reader uses, validated against the render
// spec), so the index is: read each file's count, and build the chapters that
// have none yet, one bounded step per idle frame. Nothing new is persisted;
// a later open re-reads the counts (one small file read per chapter per tick)
// and rebuilds only what the spec or a layout change invalidated. The side
// effect is that every chapter opens instantly afterwards.
class BookPageIndex {
 public:
  void reset(const std::shared_ptr<Epub>& epub);

  // One bounded step. `current` is the reader's live section for
  // `currentSpine` (never built here: the reader owns that file). Returns true
  // when the step borrowed the framebuffer (an image probe), which leaves it
  // no longer holding the page.
  bool tick(GfxRenderer& renderer, const ReaderRenderSpec& spec, int currentSpine, const Section* current,
            bool (*yieldNow)());

  // The reader is about to open `spine`: hand it over. An in-progress build of
  // it is suspended to a partial file, which the reader then resumes.
  void release(int spine);

  bool complete() const { return done; }
  bool working() const { return !done && !failed; }
  uint32_t totalPages() const { return total; }
  // 0-based index of the first page of `spine` in the whole book.
  uint32_t firstPageOf(int spine) const;
  // Book fraction at `chapterFraction` of `spine`, by pages. Only when complete().
  float fraction(int spine, float chapterFraction) const;

 private:
  std::shared_ptr<Epub> epub;
  std::vector<int32_t> pages;      // per spine, -1 = not known yet
  std::vector<uint32_t> prefix;    // pages before each spine, once complete
  std::unique_ptr<Section> building;
  int cursor = 0;
  uint32_t total = 0;
  uint32_t startedMs = 0;
  bool done = false;
  bool failed = false;
  void finish();
};
