#include "SettingsListActivity.h"

#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SettingsActivity.h"
#include "SyncStatusActivity.h"
#include "activities/home/FileBrowserActivity.h"
#include "activities/network/CrossPointWebServerActivity.h"
#include "activities/network/NetworkModeSelectionActivity.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/pocketink_wordmark.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr int LIST_OFFSET = 188;
struct Destination {
  StrId label;
  const freeink::Icon* icon;
  SettingsSection section = SettingsSection::End;
};
constexpr Destination rows[] = {{StrId::STR_CAT_DISPLAY, &icon_smartphone_32, SettingsSection::Display},
                                {StrId::STR_CAT_CONTROLS, &icon_pointer_32, SettingsSection::Controls},
                                {StrId::STR_SYNC, &icon_refresh_cw_32},
                                {StrId::STR_IMPORT_BOOKS, &icon_download_32},
                                {StrId::STR_CAT_SYSTEM, &icon_settings_32, SettingsSection::General},
                                {StrId::STR_SETTINGS_NETWORK, &icon_wifi_32, SettingsSection::Network},
                                {StrId::STR_CAT_READER, &icon_book_open_32, SettingsSection::Reader},
                                {StrId::STR_LIBRARY, &icon_library_32, SettingsSection::Library},
                                {StrId::STR_BROWSE_FILES, &icon_folder_32}};
}  // namespace

SettingsListActivity::SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SettingsSection openSection)
    : UiListActivity("SettingsList", renderer, mappedInput), pendingSection(openSection) {}

void SettingsListActivity::onEnter() {
  UiListActivity::onEnter();
  rebuildRows();
}

void SettingsListActivity::onExit() {
  UiListActivity::onExit();
  UITheme::getInstance().reload();  // Re-apply theme in case it was changed
}

void SettingsListActivity::loop() {
  if (pendingSection != SettingsSection::End) {
    const SettingsSection section = pendingSection;
    pendingSection = SettingsSection::End;
    openSection(section);
    return;
  }
  UiListActivity::loop();
}

// Rebuilds row labels; call when entering and after a section returns (the
// UI language may have changed).
void SettingsListActivity::rebuildRows() {
  static_assert(std::size(rows) == std::tuple_size_v<decltype(rowItems_)>);
  for (size_t i = 0; i < std::size(rows); ++i) {
    auto& item = rowItems_[i];
    item.label = I18N.get(rows[i].label);
    item.icon = fui::bitmapFromIcon(*rows[i].icon);
    item.value = "›";
    item.actionValue = static_cast<int16_t>(i);
  }
}

void SettingsListActivity::buildScreen(UiScreen& screen) {
  const auto a = Atelier::content(renderer, true);
  const int bottom = a.y + a.height;
  const int top = a.y + LIST_OFFSET;
  auto props = makeListProps();
  props.items = rowItems_.data();
  props.count = listCount();
  props.action = ACTION_ROW;
  if (SETTINGS.uiTheme != CrossPointSettings::LYRA) {
    screen.setContentMarginFromScreen(fullWidthContentMargin());
    const auto& theme = screen.theme();
    const int padding = mappedInput.hasTouch() ? theme.listTouchRowPaddingY : theme.listRowPaddingY;
    props.rowHeight = std::max(32, screen.target().lineHeight(theme.bodyText.font) +
                                       screen.target().lineHeight(theme.smallText.font)) +
                      2 * padding;
    syncListViewport(screen, props);
    screen.list(props);
    return;
  }
  screen.setContentMarginFromScreen({int16_t(top), 0, int16_t(renderer.getScreenHeight() - bottom), 0});
  props.rowInset = a.x;
  props.rowHeight = std::clamp((bottom - top) / 7, 54, 66);
  props.rowGap = 0;
  props.valueInset = 12;
  syncListViewport(screen, props);
  props.partialTrailingRow = false;
  screen.list(props);
  for (int i = 1; i < nav.drawnRows; ++i) {
    const int y = top + i * props.rowHeight;
    renderer.drawLine(a.x + 12, y, a.x + a.width - 12, y);
  }
}

void SettingsListActivity::activateIndex(const int index) {
  app.clearTapFlash();
  const auto& dest = rows[index];
  if (dest.section != SettingsSection::End) return openSection(dest.section);
  if (dest.label == StrId::STR_IMPORT_BOOKS) {
    auto picker = makeUniqueNoThrow<NetworkModeSelectionActivity>(renderer, mappedInput);
    if (!picker) return;
    startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
      if (result.isCancelled) return;
      auto server = makeUniqueNoThrow<CrossPointWebServerActivity>(renderer, mappedInput);
      if (!server) return;
      server->selectedMode = std::get<NetworkModeResult>(result.data).mode;
      activityManager.replaceActivity(std::move(server));
    });
    return;
  }
  std::unique_ptr<Activity> child;
  if (dest.label == StrId::STR_SYNC) child = makeUniqueNoThrow<SyncStatusActivity>(renderer, mappedInput);
  if (dest.label == StrId::STR_BROWSE_FILES) child = makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput);
  if (child) startActivityForResult(std::move(child), [this](const ActivityResult&) { requestUpdate(); });
}

void SettingsListActivity::openSection(const SettingsSection section) {
  for (size_t i = 0; i < std::size(rows); ++i)
    if (rows[i].section == section) nav.reset(i);
  auto activity = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, section);
  if (!activity) {
    LOG_ERR("SETTINGS", "OOM: SettingsActivity");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) {
    rebuildRows();
    // A theme change inside the section must restyle this screen too.
    resetUi();
    requestUpdate();
  });
}

void SettingsListActivity::onBackButton() { onGoHome(); }

void SettingsListActivity::drawChrome() {
  if (SETTINGS.uiTheme != CrossPointSettings::LYRA) {
    GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false), tr(STR_SETTINGS_TITLE),
                   CROSSPOINT_VERSION);
    return;
  }
  const auto a = Atelier::content(renderer, true);
  Atelier::header(renderer, tr(STR_SETTINGS_TITLE), mappedInput.hasTouch());
  const int top = a.y + LIST_OFFSET;
  renderer.drawRoundedRect(a.x, top - 132, a.width, 124, 2, 14, true);
  // convert_icon.py stores each column bottom-to-top in rotated panel order.
  for (int col = 0; col < 312; ++col) {
    const auto* bits = Pocketink_wordmarkIcon + (311 - col) * 10;
    for (int y = 0; y < 80; ++y) {
      if (!(bits[y / 8] & (0x80 >> (y % 8))))
        renderer.drawPixel((renderer.getScreenWidth() - 312) / 2 + col, top - 124 + y);
    }
  }
  renderer.drawCenteredText(SMALL_FONT_ID, top - 39, CROSSPOINT_VERSION);
}
