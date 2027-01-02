#pragma once
#include <BoardConfig.h>

#include <string>

#include "activities/UiListActivity.h"
#include "network/OtaConfig.h"

// Detected hardware, firmware and storage information, plus the scoped manual update action.
class AboutActivity final : public UiListActivity {
 public:
  explicit AboutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // The Picco adds a panel row and the EEGO A4 a UID row.
  static constexpr int INFO_ITEM_COUNT = 14 + FREEINK_DEVICE_PICCO + FREEINK_DEVICE_EEGO_A4;
  static constexpr int ITEM_COUNT = INFO_ITEM_COUNT + POCKETINK_OTA_ENABLED;

  void onEnter() override;

 private:
  int listCount() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  std::string rowValues_[INFO_ITEM_COUNT];
  freeink::ui::ListItem rowItems_[ITEM_COUNT]{};
};
