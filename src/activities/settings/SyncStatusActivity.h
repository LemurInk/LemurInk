#pragma once

#include "RecentBooksStore.h"
#include "activities/UiListActivity.h"
#include "util/BookProgress.h"

class SyncStatusActivity final : public UiListActivity {
 public:
  SyncStatusActivity(GfxRenderer& renderer, MappedInputManager& input);
  SyncStatusActivity(GfxRenderer& renderer, MappedInputManager& input, RecentBook book, BookProgress progress);
  void onEnter() override;

 private:
  RecentBook book;
  BookProgress progress;
  bool fromReader = false;
  bool available = false;
  bool plugins = false;
  bool saveFailed = false;
  std::string confirmed;
  void refresh();
  int listCount() const override { return plugins ? 4 : 3; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
};
