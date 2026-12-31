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
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/pocketink_wordmark.h"
#include "components/icons/settingsList.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
struct Destination {
  StrId label;
  const freeink::Icon* icon;
  SettingsSection section = SettingsSection::End;
  const freeink::Icon* lyraIcon = nullptr;
};
constexpr Destination rows[] = {{StrId::STR_CAT_DISPLAY, &icon_smartphone_32, SettingsSection::Display, &icon_sun_32},
                                {StrId::STR_CAT_CONTROLS, &icon_pointer_32, SettingsSection::Controls, &icon_copy_32},
                                {StrId::STR_SYNC, &icon_refresh_cw_32, SettingsSection::End, &icon_cloud_32},
                                {StrId::STR_IMPORT_BOOKS, &icon_download_32, SettingsSection::End, &icon_book_open_32},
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
  static const auto chevron = fui::bitmapFromIcon(icon_chevron_right_32);
  const bool lyra = SETTINGS.uiTheme == CrossPointSettings::LYRA;
  static_assert(std::size(rows) == std::tuple_size_v<decltype(rowItems_)>);
  for (size_t i = 0; i < std::size(rows); ++i) {
    auto& item = rowItems_[i];
    item.label = I18N.get(rows[i].label);
    item.icon = fui::bitmapFromIcon(lyra && rows[i].lyraIcon ? *rows[i].lyraIcon : *rows[i].icon);
    item.value = lyra ? nullptr : "›";
    item.valueIcon = lyra ? &chevron : nullptr;
    item.actionValue = static_cast<int16_t>(i);
  }
}

void SettingsListActivity::buildScreen(UiScreen& screen) {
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
  const auto a = Atelier::content(renderer, true);
  const int bottom = a.y + a.height;
  const int band = Atelier::sectionHeader(renderer, a, tr(STR_SETTINGS_TITLE), a.width);
  if (mappedInput.hasTouch()) HeaderBackTapTarget::set(a.x - 8, a.y, a.width + 16, band - a.y);
  const bool compact = a.height < 580;
  const int top = band + (compact ? 14 : 124);
  if (!compact) {
    renderer.fillRect(a.x, band - 38, 34, 4);
    renderer.drawRoundedRect(a.x, band + 18, a.width, 90, 1, 12, true);
    Atelier::sectionWaves(renderer, Rect{a.x + a.width / 3, band + 52, a.width * 2 / 3 - 6, 51});
  }
  const int center = band + (compact ? -24 : 62);
  const int logoX = a.x + 12;
  // The wordmark stores each column bottom-to-top. Combine pairs of pixels at half size.
  for (int col = 0; col < 312; ++col) {
    const auto* bits = Pocketink_wordmarkIcon + (311 - col) * 10;
    for (int y = 0; y < 80; ++y) {
      if (!(bits[y / 8] & (0x80 >> (y % 8)))) renderer.drawPixel(logoX + col / 2, center - 20 + y / 2);
    }
  }
  const int versionX = logoX + 174;
  renderer.drawText(SMALL_FONT_ID, versionX, center - 12,
                    renderer.truncatedText(SMALL_FONT_ID, CROSSPOINT_VERSION, a.x + a.width - versionX - 10).c_str());

  screen.setContentMarginFromScreen({int16_t(top), 0, int16_t(renderer.getScreenHeight() - bottom), 0});
  bool serif = true;
  for (const auto& item : rowItems_) {
    if (Atelier::headingFont(renderer, item.label) != ATELIER_SERIF_FONT_ID) serif = false;
  }
  uiTarget.setFont(fui::GfxRendererTarget::FONT_TITLE, serif ? ATELIER_TITLE_FONT_ID : UI_12_FONT_ID);
  props.labelText.font = fui::GfxRendererTarget::FONT_TITLE;
  props.rowInset = LyraMetrics::values.contentSidePadding;
  props.rowHeight = std::clamp((bottom - top) / 6, 54, 80);
  props.sidePadding = 12;
  props.textGap = 30;
  props.iconSize = 36;
  props.scrollIndicator = !mappedInput.hasTouch();
  Atelier::settingsRows(props, mappedInput.hasTouch());
  syncListViewport(screen, props);
  props.partialTrailingRow = false;
  screen.list(props);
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
  }
}
