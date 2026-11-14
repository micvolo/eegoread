#include "BookPageIndex.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <Logging.h>

#include <algorithm>

void BookPageIndex::reset(const std::shared_ptr<Epub>& book) {
  epub = book;
  building.reset();
  pages.assign(epub ? epub->getSpineItemsCount() : 0, -1);
  prefix.clear();
  cursor = 0;
  total = 0;
  startedMs = millis();
  done = false;
  failed = !epub || pages.empty();
}

void BookPageIndex::release(const int spine) {
  if (building && cursor == spine) building.reset();  // destructor suspends to a partial file
}

bool BookPageIndex::tick(GfxRenderer& renderer, const ReaderRenderSpec& spec, const int currentSpine,
                         const Section* current, bool (*yieldNow)()) {
  if (done || failed) return false;

  if (building) {
    const uint32_t loans = renderer.frameBufferLoanCount();
    if (!building->buildSomeMore(2, yieldNow)) {
      LOG_ERR("IDX", "Build of spine %d failed; book pages stay estimated", cursor);
      building.reset();
      failed = true;
    } else if (building->isBuildComplete()) {
      pages[cursor] = building->pageCount;
      building.reset();
      cursor++;
    }
    return renderer.frameBufferLoanCount() != loans;
  }

  while (cursor < static_cast<int>(pages.size()) && pages[cursor] >= 0) cursor++;
  if (cursor >= static_cast<int>(pages.size())) {
    finish();
    return false;
  }

  if (cursor == currentSpine) {
    // The reader's own chapter: wait for its build to finish, never race it.
    if (current && !current->isBuilding() && !current->isPartial()) {
      pages[cursor++] = current->pageCount;
    }
    return false;
  }

  // One chapter per tick: read its cached count, or start laying it out.
  auto section = std::make_unique<Section>(epub, cursor, renderer);
  if (section->loadSectionFile(spec) && !section->isPartial()) {
    pages[cursor++] = section->pageCount;
    return false;
  }
  if (!section->startBuild(spec)) {
    LOG_ERR("IDX", "Could not start spine %d; book pages stay estimated", cursor);
    failed = true;
    return false;
  }
  building = std::move(section);
  return false;
}

void BookPageIndex::finish() {
  prefix.resize(pages.size());
  total = 0;
  for (size_t i = 0; i < pages.size(); i++) {
    prefix[i] = total;
    total += static_cast<uint32_t>(pages[i]);
  }
  done = true;
  LOG_INF("IDX", "Book indexed: %u pages in %u spines, %lu ms", static_cast<unsigned>(total),
          static_cast<unsigned>(pages.size()), static_cast<unsigned long>(millis() - startedMs));
}

uint32_t BookPageIndex::firstPageOf(const int spine) const {
  if (!done || spine < 0 || spine >= static_cast<int>(prefix.size())) return 0;
  return prefix[spine];
}

float BookPageIndex::fraction(const int spine, const float chapterFraction) const {
  if (!done || total == 0 || spine < 0 || spine >= static_cast<int>(pages.size())) return 0.0f;
  const float page = static_cast<float>(prefix[spine]) + std::clamp(chapterFraction, 0.0f, 1.0f) * pages[spine];
  return std::clamp(page / static_cast<float>(total), 0.0f, 1.0f);
}
