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
  int coverHeight = 0;
  static constexpr int MENU_COUNT = 4;
  static constexpr freeink::ui::ActionId ACTION_BOOK = ACTION_USER;
  freeink::ui::ListItem rows[MENU_COUNT]{};
  int listCount() const override { return MENU_COUNT; }
  static void bookTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override {}
  void drawChrome() override {}
  void drawFooter() override {}
};
