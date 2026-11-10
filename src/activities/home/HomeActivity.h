#pragma once

#include <string>

#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/UiListActivity.h"
#include "components/HomeCoverCache.h"

class HomeActivity final : public UiListActivity {
 public:
  explicit HomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, HomeMenuItem = HomeMenuItem::NONE,
                        bool cleanInitialRefresh = false)
      : UiListActivity("Home", renderer, mappedInput), cleanInitialRefresh(cleanInitialRefresh), coverCache(renderer) {}
  void onEnter() override;
  void render(RenderLock&& lock) override;
  bool isHomeActivity() const override { return true; }

 private:
  bool cleanInitialRefresh;
  std::string continuePath;
  RecentBook currentBook;
  std::string coverPath;
  HomeCoverCache coverCache;
  freeink::ui::BookCardProps card;
  int coverHeight = 0;
  freeink::ui::ListItem rows[3]{};
  int listCount() const override { return continuePath.empty() ? 2 : 3; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override {}
  void drawChrome() override {}
  void drawFooter() override {}
};
