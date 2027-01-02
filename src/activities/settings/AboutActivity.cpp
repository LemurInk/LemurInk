#include "AboutActivity.h"

#include <BoardConfig.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <esp_mac.h>

#include <cstdio>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "Memory.h"
#include "PocketInk.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"
#if POCKETINK_OTA_ENABLED
#include "OtaUpdateActivity.h"
#endif

namespace fui = freeink::ui;

namespace {
enum MenuItem {
  ITEM_DEVICE = 0,
  ITEM_FIRMWARE,
  ITEM_CHIP,
  ITEM_FLASH,
  ITEM_SD_SIZE,
  ITEM_SD_USED,
  ITEM_SD_FREE,
  ITEM_DISPLAY,
#if FREEINK_DEVICE_PICCO
  ITEM_PANEL,
#endif
  ITEM_RESOLUTION,
  ITEM_TOUCH,
  ITEM_FRONTLIGHT,
  ITEM_RTC,
  ITEM_IMU,
  ITEM_MAC,
#if FREEINK_DEVICE_EEGO_A4
  ITEM_UID,
#endif
  ITEM_ENUM_COUNT,
#if POCKETINK_OTA_ENABLED
  ITEM_CHECK_UPDATES = ITEM_ENUM_COUNT,
#endif
};
static_assert(ITEM_ENUM_COUNT == AboutActivity::INFO_ITEM_COUNT, "About information rows differ");
#if POCKETINK_OTA_ENABLED
static_assert(ITEM_CHECK_UPDATES == AboutActivity::ITEM_COUNT - 1, "Update action must be the final About row");
#endif

// Deliberately hardcoded English, exempt from the tr() rule: support reads
// these screenshots across every device language, so the labels must be
// identical on every unit.
const char* const menuNames[AboutActivity::INFO_ITEM_COUNT] = {
    "Device",
    "Firmware",
    "Chip",
    "Flash",
    "SD Size",
    "SD Used",
    "SD Free",
    "Display Controller",
#if FREEINK_DEVICE_PICCO
    "Display Panel",
#endif
    "Resolution",
    "Touch",
    "Frontlight",
    "RTC",
    "Tilt Sensor (IMU)",
    "MAC Address",
#if FREEINK_DEVICE_EEGO_A4
    "UID",
#endif
};

// "14.5 GB" / "35 MB": GiB with one decimal, MiB below 1 GiB.
std::string formatBytes(const uint64_t bytes) {
  char buf[24];
  constexpr uint64_t MIB = 1024ull * 1024ull;
  constexpr uint64_t GIB = 1024ull * MIB;
  if (bytes >= GIB) {
    const uint64_t tenths = (bytes * 10 + GIB / 2) / GIB;
    snprintf(buf, sizeof(buf), "%u.%u GB", static_cast<unsigned>(tenths / 10), static_cast<unsigned>(tenths % 10));
  } else {
    snprintf(buf, sizeof(buf), "%u MB", static_cast<unsigned>((bytes + MIB / 2) / MIB));
  }
  return buf;
}

// Chip part numbers, not user prose — deliberately untranslated.
const char* displayControllerName(const BoardConfig::DisplayController c) {
  switch (c) {
    case BoardConfig::DisplayController::SSD1677:
      return "SSD1677";
    case BoardConfig::DisplayController::UC8253:
      return "UC8253";
    case BoardConfig::DisplayController::ED2208:
      return "ED2208";
    case BoardConfig::DisplayController::LgfxEpd:
      return "LovyanGFX EPD";
    case BoardConfig::DisplayController::IT8951:
      return "IT8951";
    case BoardConfig::DisplayController::UC8279:
      return "UC8279";
    case BoardConfig::DisplayController::UC8179:
      return "UC8179";
    case BoardConfig::DisplayController::UC8279C:
      return "UC8279C";
    case BoardConfig::DisplayController::Epdiy:
      return "EPDiy";
  }
  return "?";
}

const char* touchControllerName(const BoardConfig::TouchController c) {
  switch (c) {
    case BoardConfig::TouchController::None:
      return nullptr;
    case BoardConfig::TouchController::Chsc6x:
      return "CHSC6X";
    case BoardConfig::TouchController::Gt911:
      return "GT911";
    case BoardConfig::TouchController::Ft5x06:
      return "FT5x06";
    case BoardConfig::TouchController::Ft6336u:
      return "FT6336U";
    case BoardConfig::TouchController::Gslx680:
      return "GSLX680";
    case BoardConfig::TouchController::Cst816s:
      return "CST816S";
    case BoardConfig::TouchController::Tma525c:
      return "TMA525C";
  }
  return "?";
}
}  // namespace

AboutActivity::AboutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("Firmware", renderer, mappedInput) {}

const char* AboutActivity::headerTitle() const { return tr(STR_FIRMWARE); }

int AboutActivity::listCount() const {
#if POCKETINK_OTA_ENABLED
  return Frontlight.present() ? ITEM_COUNT : INFO_ITEM_COUNT;
#else
  return INFO_ITEM_COUNT;
#endif
}

void AboutActivity::onEnter() {
  UiListActivity::onEnter();
  for (int i = 0; i < INFO_ITEM_COUNT; i++) {
    rowItems_[i].label = menuNames[i];
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
#if POCKETINK_OTA_ENABLED
  rowItems_[ITEM_CHECK_UPDATES].label = tr(STR_CHECK_UPDATES);
  rowItems_[ITEM_CHECK_UPDATES].actionValue = ITEM_CHECK_UPDATES;
#endif

  char buf[32];
  // Hardware and firmware information is fixed after boot; fill it once here.
  // BoardConfig::ACTIVE reflects RUNTIME detection: selectDevice() picked the
  // profile and applyXteinkDisplayController() may have promoted the display
  // controller to the panel actually found on the bus.
  rowValues_[ITEM_DEVICE] = BoardConfig::ACTIVE.name;
#if FREEINK_DEVICE_EEGO_A4
  uint32_t uid = 0;
  if (HalSystem::getEegoUid(uid)) {
    snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(uid));
    rowValues_[ITEM_UID] = buf;
  } else {
    rowValues_[ITEM_UID] = "Error.";
  }
#endif
  rowValues_[ITEM_FIRMWARE] = POCKETINK_NAME " " CROSSPOINT_VERSION;
  snprintf(buf, sizeof(buf), "%s rev %u", ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()));
  rowValues_[ITEM_CHIP] = buf;
  snprintf(buf, sizeof(buf), "%u MB", static_cast<unsigned>(ESP.getFlashChipSize() / (1024u * 1024u)));
  rowValues_[ITEM_FLASH] = buf;
  // The profile names a boot default; boards that probe their panel (Picco,
  // Sticky) can run another driver, and the driver knows which.
  const char* liveController = display.controllerName();
  rowValues_[ITEM_DISPLAY] =
      liveController ? liveController : displayControllerName(BoardConfig::ACTIVE.displayController);
#if FREEINK_DEVICE_PICCO
  const char* panel = display.panelName();
  rowValues_[ITEM_PANEL] = panel ? panel : "Unknown";
#endif
  snprintf(buf, sizeof(buf), "%ux%u", static_cast<unsigned>(BoardConfig::ACTIVE.displayWidth),
           static_cast<unsigned>(BoardConfig::ACTIVE.displayHeight));
  rowValues_[ITEM_RESOLUTION] = buf;
  const char* touch = touchControllerName(BoardConfig::ACTIVE.touch.controller);
  rowValues_[ITEM_TOUCH] = touch ? touch : "No";
  rowValues_[ITEM_FRONTLIGHT] = Frontlight.present() ? "Yes" : "No";
  rowValues_[ITEM_RTC] = halClock.isAvailable() ? "Yes" : "No";
  rowValues_[ITEM_IMU] = halTiltSensor.isAvailable() ? "Yes" : "No";
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  rowValues_[ITEM_MAC] = buf;

  // The used-space scan walks the whole FAT (seconds on a large card): answer the press with "Loading" first.
  // onEnter runs without the render lock; take it for the popup.
  {
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  }
  // The firmware does not boot without a card, so About always has one.
  const uint64_t sdTotal = Storage.sdTotalBytes();
  rowValues_[ITEM_SD_SIZE] = formatBytes(sdTotal);
  uint64_t sdUsed = 0;
  if (Storage.sdUsedBytes(sdUsed)) {
    rowValues_[ITEM_SD_USED] = formatBytes(sdUsed);
    rowValues_[ITEM_SD_FREE] = formatBytes(sdUsed <= sdTotal ? sdTotal - sdUsed : 0);
  } else {
    rowValues_[ITEM_SD_USED] = rowValues_[ITEM_SD_FREE] = "Error.";
  }
}

void AboutActivity::buildScreen(UiScreen& screen) {
  const bool lyra = SETTINGS.uiTheme == CrossPointSettings::LYRA;
  auto margin = lyra ? safeAreaContentMargin(renderer) : fullWidthContentMargin();
  if (lyra) {
    const auto a = Atelier::content(renderer, true);
    Atelier::wordmark(renderer, a.x, margin.top + 46, 192);
    Atelier::sectionDots(renderer, Rect{a.x + 242, margin.top + 26, a.width - 242, 52});
    margin.top += 100;
  }
  screen.setContentMarginFromScreen(margin);

  for (int i = 0; i < INFO_ITEM_COUNT; i++) {
    rowItems_[i].value = rowValues_[i].c_str();
  }

  fui::ListProps props = makeListProps();
  props.items = rowItems_;
  props.count = listCount();
  props.action = ACTION_ROW;
  props.valueInset = 8;
  if (lyra && renderer.getScreenWidth() < 552) {
    props.sidePadding = 0;
    props.textGap = 8;
    props.valueInset = 0;
  }
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 1;
  syncListViewport(screen, props);
#if POCKETINK_OTA_ENABLED
  if (Frontlight.present() && drawFormWithActions(screen, props, 1)) return;
#endif
  screen.list(props);
}

void AboutActivity::activateIndex(const int index) {
#if POCKETINK_OTA_ENABLED
  if (index != ITEM_CHECK_UPDATES || !Frontlight.present()) return;
  app.clearTapFlash();
  auto activity = makeUniqueNoThrow<OtaUpdateActivity>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("SET", "OOM: OTA update (%u bytes)", static_cast<unsigned>(sizeof(OtaUpdateActivity)));
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) { requestUpdate(); });
#else
  (void)index;
#endif
}
