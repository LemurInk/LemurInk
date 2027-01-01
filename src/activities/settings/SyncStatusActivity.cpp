#include "SyncStatusActivity.h"

#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <Memory.h>

#include <ctime>
#include <utility>

#include "CrossPointSettings.h"
#include "KOReaderSettingsActivity.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "activities/reader/EpubReaderActivity.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"
#include "sync/SyncEngine.h"
#include "util/PluginEvents.h"

namespace fui = freeink::ui;

SyncStatusActivity::SyncStatusActivity(GfxRenderer& renderer, MappedInputManager& input)
    : UiListActivity("SyncStatus", renderer, input) {
  const auto& books = RECENT_BOOKS.getBooks();
  if (!books.empty()) book = books.front();
}

SyncStatusActivity::SyncStatusActivity(GfxRenderer& renderer, MappedInputManager& input, RecentBook current,
                                       BookProgress pos)
    : UiListActivity("SyncStatus", renderer, input), book(std::move(current)), progress(pos), fromReader(true) {}

void SyncStatusActivity::refresh() {
  available = !book.path.empty() && FsHelpers::hasEpubExtension(book.path) && Storage.exists(book.path.c_str());
  if (!fromReader) progress = available ? savedBookProgress(book.path) : BookProgress{};
  plugins = false;
  if (fromReader && !KOREADER_STORE.hasCredentials()) {
    for (size_t i = 0; i < static_cast<size_t>(pluginevents::Event::COUNT); ++i)
      if (pluginevents::anySubscriber(static_cast<pluginevents::Event>(i))) plugins = true;
  }
  confirmed.clear();
  if (available) {
    const time_t stamp = syncEngine::lastSuccess(book.path);
    struct tm utc{};
    char date[32];
    if (stamp && gmtime_r(&stamp, &utc) && strftime(date, sizeof(date), "%Y-%m-%d %H:%M UTC", &utc)) confirmed = date;
  }
}

void SyncStatusActivity::onEnter() {
  RenderLock lock(*this);
  refresh();
  UiListActivity::onEnter();
  nav.reset(listCount() - 1);
}

void SyncStatusActivity::onBackButton() {
  ActivityResult cancelled;
  cancelled.isCancelled = true;
  setResult(std::move(cancelled));
  finish();
}

void SyncStatusActivity::activateIndex(const int row) {
  app.clearTapFlash();
  const bool primary = row == listCount() - 1;
  if (row == 0 || (primary && !KOREADER_STORE.hasCredentials())) {
    auto setup = makeUniqueNoThrow<KOReaderSettingsActivity>(renderer, mappedInput);
    if (!setup) return;
    startActivityForResult(std::move(setup), [this](const ActivityResult&) {
      RenderLock lock(*this);
      refresh();
      nav.reset();
      requestUpdate();
    });
    return;
  }
  if (row == 1) {
    const bool old = KOREADER_STORE.getSyncOnSleep();
    KOREADER_STORE.setSyncOnSleep(!old);
    saveFailed = !KOREADER_STORE.saveToFile();
    if (saveFailed) KOREADER_STORE.setSyncOnSleep(old);
    requestUpdate();
    return;
  }
  if (!primary && plugins) {
    finish();
    return;
  }
  {
    RenderLock lock(*this);
    refresh();
  }
  if (!available || progress.percent < 0) {
    activityManager.goToLibrary();
    return;
  }
  if (fromReader) {
    finish();
    return;
  }
  // Resolve the saved offset through the normal reader layout before mapping
  // a protocol position. The radio remains off until that succeeds.
  auto reader = makeUniqueNoThrow<EpubReaderActivity>(renderer, mappedInput, book.path, false, true);
  if (reader) activityManager.replaceActivity(std::move(reader));
}

void SyncStatusActivity::buildScreen(UiScreen& screen) {
  auto& theme = UITheme::getInstance();
  const bool lyra = SETTINGS.uiTheme == CrossPointSettings::LYRA;
  auto a = lyra ? Atelier::content(renderer, true) : theme.getScreenSafeArea(renderer, true, false);
  if (!lyra) {
    GUI.drawHeader(renderer, theme.getHeaderRect(renderer, true, false), tr(STR_SYNC));
    const auto& metrics = theme.getMetrics();
    const int header = metrics.topPadding + metrics.headerHeight;
    a.y += header;
    a.height -= header;
  }
  const int bottom = a.y + a.height;
  const bool compact = bottom - a.y < (plugins ? 720 : 635);
  const int rowHeight = compact ? std::clamp((bottom - a.y - 196) / listCount(), 44, 62) : 76;
  const bool form = lyra && !compact && !plugins;
  const int top = form ? bottom - 2 * rowHeight - 154 : std::max(a.y + 138, bottom - listCount() * rowHeight - 18);
  int card = a.y + (lyra ? 54 : 6);
  const bool account = KOREADER_STORE.hasCredentials();
  const bool eligible = available && progress.percent >= 0;
  if (lyra && !compact)
    card = Atelier::sectionHeader(renderer, a, tr(STR_SYNC), a.width, true) + 32;
  else if (lyra)
    Atelier::header(renderer, tr(STR_SYNC), mappedInput.hasTouch());
  const auto label = [&](int y, const char* text) {
    UITheme::drawCenteredText(renderer, a, SMALL_FONT_ID, y,
                              renderer.truncatedText(SMALL_FONT_ID, text, a.width - 28).c_str());
  };
  const auto title = book.path.empty()    ? std::string(tr(STR_SELECT_BOOK))
                     : book.title.empty() ? FsHelpers::getFileNameWithoutExtension(book.path)
                                          : book.title;
  if (lyra && !compact && !book.path.empty()) {
    const int height = std::min(184, top - card - (form ? 22 : 86));
    const int x = a.x + height * 3 / 4 + 22;
    const int width = a.x + a.width - x;
    Atelier::cover(renderer, Rect{a.x, card, height * 3 / 4, height},
                   book.coverBmpPath.empty()
                       ? ""
                       : UITheme::getCoverThumbPath(book.coverBmpPath, Atelier::homeCoverHeight(renderer)),
                   title.c_str());
    renderer.drawText(SMALL_FONT_ID, x, card,
                      renderer.truncatedText(SMALL_FONT_ID, book.author.c_str(), width).c_str());
    renderer.drawText(UI_12_FONT_ID, x, card + 34,
                      renderer.truncatedText(UI_12_FONT_ID, title.c_str(), width, EpdFontFamily::BOLD).c_str(), true,
                      EpdFontFamily::BOLD);
    if (eligible) {
      char value[48];
      snprintf(value, sizeof(value), "%d%%", progress.percent);
      Atelier::progress(renderer, Rect{x, card + 101, width - 82, 8}, progress.percent);
      renderer.drawText(UI_10_FONT_ID, x + width - 72, card + 88, value);
      if (progress.total) {
        snprintf(value, sizeof(value), tr(STR_CHAPTER_PAGES), progress.page, progress.total);
        renderer.drawText(SMALL_FONT_ID, x, card + 132, renderer.truncatedText(SMALL_FONT_ID, value, width).c_str());
      }
    } else if (available) {
      Atelier::progress(renderer, Rect{x, card + 101, width, 8}, 0);
      renderer.drawText(UI_10_FONT_ID, x, card + 120,
                        renderer
                            .truncatedText(UI_10_FONT_ID, progress.unread ? tr(STR_NOT_STARTED) : tr(STR_NOT_SET),
                                           width, EpdFontFamily::ITALIC)
                            .c_str(),
                        true, EpdFontFamily::ITALIC);
    }
  } else {
    UITheme::drawCenteredText(
        renderer, a, UI_12_FONT_ID, card + (compact ? 0 : 24),
        renderer.truncatedText(UI_12_FONT_ID, title.c_str(), a.width - 32, EpdFontFamily::BOLD).c_str(), true,
        EpdFontFamily::BOLD);
    if (!compact) label(card + 70, book.author.c_str());
    if (eligible) {
      char value[24];
      snprintf(value, sizeof(value), "%d%%", progress.percent);
      const int y = card + (compact ? 36 : 116);
      Atelier::progress(renderer, Rect{a.x + 24, y + 10, a.width - 110, 9}, progress.percent);
      renderer.drawText(UI_10_FONT_ID, a.x + a.width - 72, y, value);
      if (!compact && progress.total) {
        snprintf(value, sizeof(value), tr(STR_CHAPTER_PAGES), progress.page, progress.total);
        label(y + 44, value);
      }
    }
  }
  const char* status = !account     ? tr(STR_NO_CREDENTIALS_MSG)
                       : !available ? tr(STR_SELECT_BOOK)
                       : !eligible  ? tr(STR_NO_PROGRESS)
                                    : tr(STR_SYNC_AVAILABLE);
  if (form) {
    for (int x = a.x + 6; x < a.x + a.width - 6; x += 2) renderer.drawPixel(x, top);
  }
  const int statusY = form ? top + 2 * rowHeight + (confirmed.empty() ? 22 : 6) : top - (compact ? 28 : 76);
  label(statusY, saveFailed ? tr(STR_PREF_SAVE_FAILED) : status);
  if (!confirmed.empty() && (!compact || top - card >= 140))
    label(form ? statusY + 28 : top - (compact ? 56 : 40), (std::string(tr(STR_LAST_SYNC)) + "  " + confirmed).c_str());

  screen.setContentMarginFromScreen({int16_t(top), int16_t(renderer.getScreenWidth() - a.x - a.width),
                                     int16_t(renderer.getScreenHeight() - bottom), int16_t(a.x)});
  fui::ListItem items[4]{};
  items[0].label = tr(STR_SYNC_ACCOUNT);
  const auto service = KOREADER_STORE.getServerType();
  items[0].value = !account                                    ? tr(STR_NONE_OPT)
                   : service == KOReaderServerType::KOSYNC     ? tr(STR_KOSYNC_SERVER)
                   : service == KOReaderServerType::CROSSPOINT ? tr(STR_CROSSPOINT)
                                                               : tr(STR_OTHER);
  items[1].label = tr(STR_SYNC_ON_SLEEP);
  GUI.setCheckboxRow(items[1], KOREADER_STORE.getSyncOnSleep());
  if (plugins) items[2].label = tr(STR_PLUGINS);
  items[listCount() - 1].label = !account ? tr(STR_SYNC_SETUP) : !eligible ? tr(STR_SELECT_BOOK) : tr(STR_SYNC_NOW);
  for (int i = 0; i < listCount(); ++i) items[i].actionValue = i;
  auto props = makeListProps();
  props.items = items;
  props.action = ACTION_ROW;
  props.count = listCount();
  if (lyra) {
    props.labelText = screen.theme().bodyText;
    props.labelText.bold = true;
    props.valueText = screen.theme().smallText;
    props.valueText.bold = true;
  }
  props.rowHeight = rowHeight;
  props.rowGap = 0;
  props.rowInset = 0;
  if (form && drawFormWithActions(screen, props, 1)) return;
  syncListViewport(screen, props);
  props.partialTrailingRow = false;
  screen.list(props);
  const int primary = listCount() - 1 - nav.top;
  if (lyra && primary >= 0 && primary < nav.drawnRows) {
    const int y = top + primary * rowHeight;
    renderer.fillRect(a.x, y, a.width, rowHeight, false);
    Atelier::primaryButton(renderer, Rect{a.x + 5, y + 5, a.width - 10, rowHeight - 10}, items[listCount() - 1].label);
    if (nav.selected == listCount() - 1) renderer.drawRoundedRect(a.x, y, a.width, rowHeight, 2, rowHeight / 2, true);
  }
}
