#include "HomeActivity.h"

#include <Bitmap.h>
#include <CoverToBmpConverter.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Memory.h>
#include <Txt.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/icons/book.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

namespace {
using Atelier::ACTION_HEIGHT;
constexpr int MORE_COVER_HEIGHT = 102;

Rect actionArea(const GfxRenderer& renderer, int count, int index) {
  const auto safe = UITheme::getContentArea(renderer);
  const int width = safe.width / count;
  const int x = safe.x + index * width;
  return Rect{x, safe.y + safe.height - ACTION_HEIGHT, width, ACTION_HEIGHT};
}

Rect primaryCoverRect(const GfxRenderer& renderer, const Rect& area) {
  const int height = Atelier::homeCoverHeight(renderer);
  const int width = std::min(area.width * 56 / 100, height * 3 / 4);
  return Rect{area.x, area.y + 74, width, height};
}
}  // namespace

int HomeActivity::getMenuItemCount() const {
  if (primary()) return 2 + hasContinueReading;
  int count = 4;  // File Browser, Library, File transfer, Settings
  if (!recentBooks.empty()) {
    count += recentBooks.size();
  }
  if (slotItem() != HomeMenuItem::NONE) {
    count++;
  }
  return count;
}

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(coverGridUi ? maxBooks : std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& book : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    // Skip if file no longer exists
    if (RecentBooksStore::isMissing(book)) {
      if (primary()) {
        missing = true;
        break;
      }
      continue;
    }

    // Keep the current file on its card; other recents follow Library eligibility.
    if (!recentBooks.empty() && !library::isLibraryBookFile(book.path)) continue;

    recentBooks.push_back(book);
  }
}

void HomeActivity::fillCoverGridFromLibrary() {
  if (recentBooks.size() >= CoverGridHomeUi::MAX_BOOKS) return;
  // Keep the index and record together off the task stack; reuse for every row.
  struct LibraryReader {
    library::LibraryIndexFile index;
    library::ClixRecord record;
  };
  auto reader = makeUniqueNoThrow<LibraryReader>();
  if (!reader) {
    LOG_ERR("HOME", "OOM: library index");
    return;
  }
  auto& index = reader->index;
  auto& record = reader->record;
  if (!index.open(library::libraryIndexPath())) {
    index.close();
    GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
    library::BuildStats stats;
    if (!library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0) ||
        !index.open(library::libraryIndexPath())) {
      LOG_ERR("HOME", "Cannot populate cover grid from library");
      return;
    }
  }
  for (uint16_t row = 0; row < index.bookCount() && recentBooks.size() < CoverGridHomeUi::MAX_BOOKS; ++row) {
    RecentBook book;
    if (!index.readRecord(index.ordinalForRow(library::SortOrder::RecentDesc, row), record) ||
        !index.readPath(record, book.path))
      continue;
    if (std::any_of(recentBooks.begin(), recentBooks.end(),
                    [&](const RecentBook& existing) { return existing.path == book.path; }) ||
        RecentBooksStore::isMissing(book))
      continue;
    if (!index.readTitle(record, book.title) && !index.readName(record, book.title)) continue;
    index.readAuthor(record, book.author);
    if (index.ioFailed()) break;
    recentBooks.push_back(std::move(book));
  }
}

// Books whose cover could not be made this boot; not tried again on every
// return to Home.
static std::vector<std::string> gridCoverFailures;

static bool gridCoverFailed(const std::string& path) {
  return std::find(gridCoverFailures.begin(), gridCoverFailures.end(), path) != gridCoverFailures.end();
}

void HomeActivity::resolveGridCoverPaths() {
  for (auto& book : recentBooks) {
    if (gridCoverFailed(book.path)) {
      book.coverBmpPath.clear();
      continue;
    }
    if (!book.coverBmpPath.empty()) continue;
    // Constructors only derive cache paths; no metadata parsing or image generation.
    // Keep these large objects off the task stack and release each before the next book.
    if (FsHelpers::hasReflowableBookExtension(book.path)) {
      auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
      if (!epub) {
        LOG_ERR("HOME", "OOM: EPUB thumbnail path");
        continue;
      }
      book.coverBmpPath = epub->getThumbBmpPath();
    } else if (FsHelpers::hasXtcExtension(book.path)) {
      auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
      if (!xtc) {
        LOG_ERR("HOME", "OOM: XTC thumbnail path");
        continue;
      }
      book.coverBmpPath = xtc->getThumbBmpPath();
    }
  }
}

void HomeActivity::loadGridCover(RecentBook& book, int height, bool& showingLoading, Rect& popupRect) {
  if (gridCoverFailed(book.path)) {
    book.coverBmpPath.clear();
    return;
  }
  if (!book.coverBmpPath.empty() && Storage.exists(UITheme::getCoverThumbPath(book.coverBmpPath, height).c_str()))
    return;

  const auto showLoadingOnce = [&] {
    if (showingLoading) return;
    showingLoading = true;
    popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
    GUI.fillPopupProgress(renderer, popupRect, 0);
  };

  // Only one parser lives at a time; EPUB/XTC objects exceed the stack budget.
  if (FsHelpers::hasReflowableBookExtension(book.path)) {
    auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (!epub) {
      LOG_ERR("HOME", "OOM: cover EPUB");
      return;
    }
    book.coverBmpPath = epub->getThumbBmpPath();
    const auto thumbPath = epub->getThumbBmpPath(UITheme::coverThumbPixels(height));
    if (Storage.exists(thumbPath.c_str())) return;

    const bool isTextBook = Txt::isTxtOrMd(book.path);
    const auto companionCover = isTextBook ? Txt::findCompanionCoverImage(book.path) : std::string();
    if (isTextBook && companionCover.empty()) {
      gridCoverFailures.push_back(book.path);
      book.coverBmpPath.clear();
      return;
    }

    showLoadingOnce();
    if (isTextBook) {
      epub->setupCacheDir();
      if (CoverToBmpConverter::coverFileToBmpFile(companionCover, thumbPath, UITheme::coverThumbPixels(height))) return;
    } else if (epub->generateThumbBmpFromSource(UITheme::coverThumbPixels(height))) {
      return;
    }
  } else if (FsHelpers::hasXtcExtension(book.path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
    if (!xtc) {
      LOG_ERR("HOME", "OOM: cover XTC");
      return;
    }
    book.coverBmpPath = xtc->getThumbBmpPath();
    if (Storage.exists(xtc->getThumbBmpPath(UITheme::coverThumbPixels(height)).c_str())) return;
    if (xtc->load()) {
      showLoadingOnce();
      if (xtc->generateThumbBmp(UITheme::coverThumbPixels(height))) return;
    }
  }
  gridCoverFailures.push_back(book.path);
  book.coverBmpPath.clear();
}

bool HomeActivity::loadRecentCovers(int coverHeight) {
  recentsLoading = true;
  bool gridChanged = false;
  bool showingLoading = false;
  Rect popupRect;

  int progress = 0;
  for (RecentBook& book : recentBooks) {
    // The cover grid shares one slot size; generating at any other height
    // would rescale the dithered thumb at draw time and alias badly.
    const int thumbHeight = coverGridUi ? coverGridUi->thumbHeightFor() : coverHeight;
    if (coverGridUi) {
      const bool hadPath = !book.coverBmpPath.empty();
      loadGridCover(book, thumbHeight, showingLoading, popupRect);
      gridChanged = gridChanged || showingLoading || hadPath != !book.coverBmpPath.empty();
      ++progress;
      if (showingLoading) GUI.fillPopupProgress(renderer, popupRect, progress * 100 / recentBooks.size());
      continue;
    }
    if (!book.coverBmpPath.empty()) {
      std::string coverPath = UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight);
      if (!Storage.exists(coverPath.c_str())) {
        // If epub/txt/md, try to load the metadata for title/author and cover
        if (FsHelpers::hasReflowableBookExtension(book.path)) {
          Epub epub(book.path, "/.crosspoint");
          // Skip loading css since we only need metadata here
          const bool cacheLoaded = epub.load(false, true);

          // Try to generate thumbnail image for Continue Reading card
          if (!showingLoading) {
            showingLoading = true;
            popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
          }
          GUI.fillPopupProgress(renderer, popupRect, 10 + progress * (90 / recentBooks.size()));
          // Without a book cache (e.g. after "Delete Book Cache") there is no cached metadata,
          // so read the cover location straight from the EPUB.
          bool success = cacheLoaded ? epub.generateThumbBmp(UITheme::coverThumbPixels(thumbHeight))
                                     : epub.generateThumbBmpFromSource(UITheme::coverThumbPixels(thumbHeight));
          // A cache moved from older firmware leaves the stored path stale.
          book.coverBmpPath = success ? epub.getThumbBmpPath() : "";
          RECENT_BOOKS.updateBook(book.path, book.title, book.author, book.coverBmpPath);
          coverRendered = false;
          requestUpdate();
        } else if (FsHelpers::hasXtcExtension(book.path)) {
          // Handle XTC file
          Xtc xtc(book.path, "/.crosspoint");
          if (xtc.load()) {
            // Try to generate thumbnail image for Continue Reading card
            if (!showingLoading) {
              showingLoading = true;
              popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
            }
            GUI.fillPopupProgress(renderer, popupRect, 10 + progress * (90 / recentBooks.size()));
            bool success = xtc.generateThumbBmp(UITheme::coverThumbPixels(thumbHeight));
            if (!success) {
              RECENT_BOOKS.updateBook(book.path, book.title, book.author, "");
              book.coverBmpPath = "";
            }
            coverRendered = false;
            requestUpdate();
          }
        }
      }
    }
    progress++;
  }

  recentsLoaded = true;
  recentsLoading = false;
  return gridChanged;
}

void HomeActivity::onEnter() {
  Activity::onEnter();

  hasOpdsServers = OPDS_STORE.hasServers();
  // Plugin System is the global opt-in. Once enabled, expose the Plugins entry
  // even when no SD plugins are installed yet so Plugin Hub can be installed
  // from inside the Plugins screen (or users can sideload plugins manually).
  hasPlugins = SETTINGS.pluginsEnabled != 0;

  const auto& metrics = UITheme::getInstance().getMetrics();
  if (UITheme::getInstance().hasCoverGridHome()) {
    // Screen-lifetime interaction tables and component properties exceed the stack budget.
    coverGridUi = makeUniqueNoThrow<CoverGridHomeUi>(renderer);
    if (!coverGridUi) LOG_ERR("HOME", "OOM: cover grid UI; using standard home");
  }
  loadRecentBooks(coverGridUi ? CoverGridHomeUi::MAX_BOOKS : metrics.homeRecentBooksCount);
  hasContinueReading = !recentBooks.empty();
  if (coverGridUi) {
    fillCoverGridFromLibrary();
    resolveGridCoverPaths();
    const HomeMenuItem slot = slotItem();
    coverGridUi->begin(recentBooks,
                       slot == HomeMenuItem::PLUGINS        ? CoverGridHomeUi::SlotTab::PLUGINS
                       : slot == HomeMenuItem::OPDS_BROWSER ? CoverGridHomeUi::SlotTab::OPDS
                                                            : CoverGridHomeUi::SlotTab::NONE,
                       hasContinueReading);
  } else if (hasContinueReading &&
             (SETTINGS.uiTheme == CrossPointSettings::LYRA || SETTINGS.uiTheme == CrossPointSettings::COVER_GRID)) {
    auto& book = recentBooks.front();
    if (book.title.empty()) book.title = FsHelpers::getFileNameWithoutExtension(book.path);
    progress = savedBookProgress(book.path, true);
  }

  const auto base = static_cast<int>(recentBooks.size());
  selectorIndex = initialMenuItem == HomeMenuItem::NONE ? 0 : base + menuItemToIndex(initialMenuItem, slotItem());

  showPrimaryFocus = !mappedInput.hasTouch() || initialMenuItem != HomeMenuItem::NONE;
  if (primary() && initialMenuItem != HomeMenuItem::NONE) {
    selectorIndex = base + (initialMenuItem == HomeMenuItem::SETTINGS_MENU);
    more = initialMenuItem != HomeMenuItem::LIBRARY && initialMenuItem != HomeMenuItem::SETTINGS_MENU;
    if (more) selectorIndex = base + menuItemToIndex(initialMenuItem, slotItem());
  }

  // Trigger first update
  requestUpdate();
}

void HomeActivity::onExit() {
  Activity::onExit();

  coverGridUi.reset();

  // Free the stored cover buffer if any
  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  coverBuffer = static_cast<uint8_t*>(malloc(needed));
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  coverBufferInverted = display.isInverted();
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize)) {
    free(coverBuffer);
    coverBuffer = nullptr;
    coverBufferSize = 0;
    return false;
  }
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer || coverRectW <= 0 || coverRectH <= 0) return false;
  return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize);
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::loop() {
  const int menuCount = getMenuItemCount();
  const auto& metrics = UITheme::getInstance().getMetrics();

  auto activateSelection = [this] {
    if (selectorIndex < recentBooks.size()) {
      onRecentBookSelected(recentBooks[selectorIndex].path);
      return;
    }
    const int menuIndex = selectorIndex - static_cast<int>(recentBooks.size());
    if (primary()) {
      if (menuIndex == 0)
        onLibraryOpen();
      else
        onSettingsOpen();
      return;
    }
    switch (indexToMenuItem(menuIndex, slotItem())) {
      case HomeMenuItem::FILE_BROWSER:
        onFileBrowserOpen();
        break;
      case HomeMenuItem::LIBRARY:
        onLibraryOpen();
        break;
      case HomeMenuItem::PLUGINS:
        onPluginsOpen();
        break;
      case HomeMenuItem::OPDS_BROWSER:
        onOpdsBrowserOpen();
        break;
      case HomeMenuItem::FILE_TRANSFER:
        onFileTransferOpen();
        break;
      case HomeMenuItem::SETTINGS_MENU:
        onSettingsOpen();
        break;
      default:
        break;
    }
  };

  // Cover grid home splits navigation by button group (see below); the flat
  // next/previous cycle is for the classic list home only.
  if (!coverGridUi) {
    buttonNavigator.onNext([this, menuCount] {
      showPrimaryFocus = true;
      selectorIndex = ButtonNavigator::nextIndex(selectorIndex, menuCount);
      requestUpdate();
    });

    buttonNavigator.onPrevious([this, menuCount] {
      showPrimaryFocus = true;
      selectorIndex = ButtonNavigator::previousIndex(selectorIndex, menuCount);
      requestUpdate();
    });
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    showPrimaryFocus = true;
    selectorIndex = ButtonNavigator::nextIndex(selectorIndex, menuCount);
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    showPrimaryFocus = true;
    selectorIndex = ButtonNavigator::previousIndex(selectorIndex, menuCount);
    requestUpdate();
    return;
  }

  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    int x, y;
    const auto a = Atelier::content(renderer);
    const bool tap = mappedInput.wasScreenTapped(x, y);
    if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, 700) ||
        (more && mappedInput.wasReleased(MappedInputManager::Button::Back)) ||
        (!more && tap && x >= a.x + a.width - 135 && x < a.x + a.width && y >= a.y && y < a.y + 56)) {
      RenderLock lock(*this);
      more = !more;
      selectorIndex = more ? hasContinueReading : 0;
      freeCoverBuffer();
      coverRendered = false;
      recentsLoaded = false;
      requestUpdate();
      return;
    }
    if (!more) {
      if (tap) {
        const auto cover = primaryCoverRect(renderer, a);
        if (hasContinueReading && x >= cover.x && x < cover.x + cover.width && y >= cover.y &&
            y < cover.y + cover.height) {
          haptic_feedback::touchAction();
          onRecentBookSelected(recentBooks.front().path);
          return;
        }
        const auto first = actionArea(renderer, menuCount, 0);
        const auto last = actionArea(renderer, menuCount, menuCount - 1);
        if (x >= first.x && x < last.x + last.width && y >= first.y && y < first.y + first.height) {
          selectorIndex = (x - first.x) / first.width;
          haptic_feedback::touchAction();
          activateSelection();
          return;
        }
      }
      if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
        activateSelection();
      } else if (hasContinueReading && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
        onRecentBookSelected(recentBooks.front().path);
      }
      return;
    }
  }

  // Back is otherwise unused on the home menu: open the most recently read
  // book directly (recentBooks is most-recent-first and already pruned of
  // files missing from the SD card).
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && hasContinueReading && !recentBooks.empty()) {
    onRecentBookSelected(recentBooks[0].path);
    return;
  }

  if (coverGridUi) {
    const int touched = coverGridUi->selectedAction(mappedInput);
    if (touched >= 0 && touched < menuCount) {
      selectorIndex = touched;
      activateSelection();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      activateSelection();
      return;
    }
    // Side page buttons walk the covers, front Left/Right walk the tabs
    // (selectorIndex is flat: books first, then the tab items). A press while
    // selection sits in the other band jumps into this band first.
    const int bookCount = static_cast<int>(recentBooks.size());
    const auto cycleBand = [this](const int base, const int count, const int dir) {
      if (count <= 0) return;
      int idx = selectorIndex - base;
      if (idx < 0 || idx >= count) {
        idx = dir > 0 ? 0 : count - 1;
      } else {
        idx = (idx + count + dir) % count;
      }
      selectorIndex = base + idx;
      requestUpdate();
    };
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up},
                                         [&cycleBand, bookCount] { cycleBand(0, bookCount, -1); });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down},
                                         [&cycleBand, bookCount] { cycleBand(0, bookCount, +1); });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this, &cycleBand] {
      const int bookCount = static_cast<int>(recentBooks.size());
      cycleBand(bookCount, getMenuItemCount() - bookCount, -1);
    });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this, &cycleBand] {
      const int bookCount = static_cast<int>(recentBooks.size());
      cycleBand(bookCount, getMenuItemCount() - bookCount, +1);
    });
    return;
  }

  // Match the rendered cover grid, which lays tiles inside getContentArea()
  // (origin content.x + contentSidePadding, span content.width). Using
  // screen-relative getScreenWidth()/contentSidePadding here offset the touch
  // targets from the drawn covers by content.x on bezel-inset panels (EEGO A4).
  const Rect content = UITheme::getInstance().getContentArea(renderer);
  const int coverColumnCount = std::max(1, metrics.homeRecentBooksCount);
  const int recentCount = std::min(static_cast<int>(recentBooks.size()), coverColumnCount);
  const int coverColumnWidth = (content.width - 2 * metrics.contentSidePadding) / coverColumnCount;
  int touchedBook = -1;
  const auto coverTouch = mappedInput.colTouch(
      touchedBook, content.x + metrics.contentSidePadding, coverColumnWidth, recentCount,
      more ? metrics.homeTopPadding + metrics.homeCoverTileHeight - MORE_COVER_HEIGHT - 6 : metrics.homeTopPadding,
      metrics.homeTopPadding + metrics.homeCoverTileHeight, coverColumnWidth);
  if (coverTouch != MappedInputManager::RowTouch::None) {
    // No touch-down highlight: repainting it cost a full panel refresh before
    // the tap's own. The tap selects and activates in one refresh.
    if (coverTouch != MappedInputManager::RowTouch::Down) {
      selectorIndex = touchedBook;
      haptic_feedback::touchAction();
      activateSelection();
    }
    return;
  }

  const int menuTop = metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.homeMenuTopOffset;
  const int renderedMenuCount =
      menuCount - (metrics.homeContinueReadingInMenu ? 0 : static_cast<int>(recentBooks.size()));
  int menuRow = -1;
  // Row height from the theme, not the metrics table: RoundedRaff draws
  // font-derived rows and the touch grid must match the visuals exactly.
  const int menuRowHeight = GUI.getMenuRowHeight(renderer);
  const auto menuTouch = mappedInput.rowTouch(menuRow, menuTop, menuRowHeight + metrics.menuSpacing, renderedMenuCount,
                                              0, INT32_MAX, menuRowHeight);
  if (menuTouch != MappedInputManager::RowTouch::None) {
    const int touchedIndex =
        metrics.homeContinueReadingInMenu ? menuRow : menuRow + static_cast<int>(recentBooks.size());
    if (menuTouch != MappedInputManager::RowTouch::Down) {  // no touch-down highlight, as above
      selectorIndex = touchedIndex;
      haptic_feedback::touchAction();
      activateSelection();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelection();
  }
}

void HomeActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  // Content columns clear the bezel insets on rounded panels. The header
  // self-insets in drawHeader, so only the cover/menu need it here.
  const Rect content = UITheme::getInstance().getContentArea(renderer);

  renderer.clearScreen();
  if (primary()) {
    drawPrimary();
    renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH
                                                                   : HalDisplay::FAST_REFRESH);
    firstRenderDone = true;
    return;
  }
  if (coverGridUi) {
    const auto drawGrid = [&] {
      renderer.clearScreen();
      coverGridUi->setSelection(selectorIndex);
      UITheme::getInstance().drawCoverGridHome(*coverGridUi);
      // Front Left/Right walk the tabs, so their hints read Left/Right; the
      // side page buttons (unhinted) walk the covers.
      const auto labels = mappedInput.mapLabels(hasContinueReading ? tr(STR_RESUME) : "", tr(STR_SELECT),
                                                tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    };
    drawGrid();
    // Slot heights are recorded during the draw above; a change (first layout
    // pass, orientation switch) means the paths must point at those sizes and
    // any missing thumbs must be generated. Resolve the covers before the
    // panel is touched and redraw into the framebuffer, so Home paints once
    // instead of three e-ink refreshes (placeholder, placeholder, covers).
    const bool heightChanged = coverGridUi->takeThumbHeightChanged();
    if (heightChanged) {
      coverGridUi->refreshCoverPaths();
      recentsLoaded = false;
    }
    // Redraw only when the covers changed: the draw above already used them.
    if (!recentsLoaded && !recentsLoading && (loadRecentCovers(CoverGridHomeUi::THUMB_HEIGHT) || heightChanged)) {
      coverGridUi->refreshCoverPaths();
      drawGrid();
      if (coverGridUi->takeThumbHeightChanged()) {
        coverGridUi->refreshCoverPaths();
        recentsLoaded = false;
        requestUpdate();
      }
    }
    renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH
                                                                   : HalDisplay::FAST_REFRESH);
    firstRenderDone = true;
    return;
  }
  // A cover snapshot from the other output polarity holds the other byte form (night mode keeps images pre-inverted so
  // they stay positive): pasting it back after a theme switch showed the cover as a negative. Redraw it instead.
  if (coverBufferStored && coverBufferInverted != display.isInverted()) {
    freeCoverBuffer();
    coverRendered = false;
  }
  bool bufferRestored = coverRendered && coverBufferStored && restoreCoverBuffer();
#if CROSSPOINT_GRAY_UI
  // A snapshot that cannot be pasted back (taken without the gray levels a
  // gray frame needs) is dropped, so the theme draws the cover from its file.
  if (coverRendered && coverBufferStored && !bufferRestored) {
    freeCoverBuffer();
    coverRendered = false;
  }
#endif

  if (more && SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    constexpr int height = MORE_COVER_HEIGHT;
    if (!recentsLoaded && hasContinueReading) {
      loadRecentCovers(Atelier::homeCoverHeight(renderer));
      renderer.clearScreen();
    }
    const auto area = Atelier::content(renderer, true);
    Atelier::sectionHeader(renderer, area, tr(STR_TOOL_MORE), area.width, true);
    if (!recentBooks.empty()) {
      const auto& book = recentBooks.front();
      const int y = metrics.homeTopPadding + metrics.homeCoverTileHeight - height - 6;
      if (selectorIndex == 0) renderer.drawRoundedRect(area.x, y - 4, area.width, height + 8, 2, 12, true);
      Atelier::cover(renderer, Rect{area.x + 8, y, 76, height},
                     book.coverBmpPath.empty()
                         ? ""
                         : UITheme::getCoverThumbPath(book.coverBmpPath, Atelier::homeCoverHeight(renderer)),
                     book.title.c_str());
      renderer.drawText(
          UI_12_FONT_ID, area.x + 102, y + 12,
          renderer.truncatedText(UI_12_FONT_ID, book.title.c_str(), area.width - 112, EpdFontFamily::BOLD).c_str(),
          true, EpdFontFamily::BOLD);
      renderer.drawText(
          UI_10_FONT_ID, area.x + 102, y + 56,
          renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), area.width - 112, EpdFontFamily::ITALIC).c_str(),
          true, EpdFontFamily::ITALIC);
    }
  } else {
    // Band spans topPadding..homeTopPadding: the cover tile starts at the fixed
    // homeTopPadding, so the height must shrink by topPadding or the band (and a
    // centered title, e.g. RoundedRaff's book title) sinks into the tile.
    // Home is the stack root: no back button in its header.
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.homeTopPadding - metrics.topPadding},
                   metrics.homeContinueReadingInMenu && !recentBooks.empty() ? recentBooks[0].title.c_str() : nullptr,
                   nullptr, false);

    // Record the tile rect so storeCoverBuffer (called from the theme) knows
    // which sub-region of the framebuffer to snapshot. ~16 KB in Portrait
    // instead of the 48 KB full framebuffer the previous bind captured.
    coverRectX = content.x;
    coverRectY = metrics.homeTopPadding;
    coverRectW = content.width;
    coverRectH = metrics.homeCoverTileHeight;

    GUI.drawRecentBookCover(renderer,
                            Rect{content.x, metrics.homeTopPadding, content.width, metrics.homeCoverTileHeight},
                            recentBooks, selectorIndex, coverRendered, coverBufferStored, bufferRestored,
                            std::bind(&HomeActivity::storeCoverBuffer, this), progress.percent);
  }

  // Build menu items dynamically
  std::vector<const char*> menuItems = {tr(STR_BROWSE_FILES), tr(STR_LIBRARY), tr(STR_FILE_TRANSFER),
                                        tr(STR_SETTINGS_TITLE)};
  std::vector<UIIcon> menuIcons = {Folder, Library, Transfer, Settings};

  if (slotItem() != HomeMenuItem::NONE) {
    menuItems.insert(menuItems.begin() + 2, hasPlugins ? tr(STR_PLUGINS) : tr(STR_OPDS_BROWSER));
    menuIcons.insert(menuIcons.begin() + 2, hasPlugins ? Plugins : Book);
  }

  if (metrics.homeContinueReadingInMenu && !recentBooks.empty()) {
    // Insert Continue Reading at the top if enabled in theme
    menuItems.insert(menuItems.begin(), tr(STR_CONTINUE_READING));
    menuIcons.insert(menuIcons.begin(), Book);
  }

  GUI.drawButtonMenu(
      renderer,
      Rect{content.x, metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.homeMenuTopOffset, content.width,
           pageHeight - (metrics.headerHeight + metrics.homeTopPadding + metrics.verticalSpacing +
                         metrics.homeMenuTopOffset + metrics.buttonHintsHeight)},
      static_cast<int>(menuItems.size()),
      metrics.homeContinueReadingInMenu ? selectorIndex : selectorIndex - recentBooks.size(),
      [&menuItems](int index) { return std::string(menuItems[index]); },
      [&menuIcons](int index) { return menuIcons[index]; });

  const auto labels = mappedInput.mapLabels(recentBooks.empty() ? "" : tr(STR_RESUME), tr(STR_SELECT), tr(STR_DIR_UP),
                                            tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);

  firstRenderDone = true;
  if (!recentsLoaded && !recentsLoading) {
    recentsLoading = true;
    const int themeThumbHeight = GUI.homeCoverThumbHeight(renderer);
    loadRecentCovers(themeThumbHeight > 0 ? themeThumbHeight : metrics.homeCoverHeight);
  }
}

bool HomeActivity::primary() const { return SETTINGS.uiTheme == CrossPointSettings::LYRA && !more; }

void HomeActivity::drawPrimary() {
  HeaderBackTapTarget::clear();
  const auto a = Atelier::content(renderer);
  const int bottom = a.y + a.height - ACTION_HEIGHT;
  const auto coverRect = primaryCoverRect(renderer, a);
  const int artHeight = coverRect.height;
  const int artWidth = coverRect.width;
  if (!recentsLoaded && hasContinueReading) {
    loadRecentCovers(artHeight);
    renderer.clearScreen();
  }
  Atelier::status(renderer);
  const int right = a.x + a.width;
  Atelier::wordmark(renderer, a.x, a.y + 32, 148);
  const auto moreLabel = renderer.truncatedText(UI_10_FONT_ID, tr(STR_TOOL_MORE), 96, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID,
                    right - 36 - renderer.getTextWidth(UI_10_FONT_ID, moreLabel.c_str(), EpdFontFamily::BOLD), a.y + 16,
                    moreLabel.c_str(), true, EpdFontFamily::BOLD);
  for (int i = 0; i < 3; ++i) renderer.fillRoundedRect(right - 24 + i * 9, a.y + 30, 5, 5, 2, Color::Black);
  renderer.drawLine(a.x, bottom, right - 1, bottom);
  if (hasContinueReading) {
    const auto& book = recentBooks.front();
    const int y = coverRect.y;
    const int meta = y + artHeight + 8;
    const int text = a.x + artWidth + 24;
    const int mid = y + artHeight / 2;
    const int d = std::min(artHeight, a.width * 3 / 5);
    renderer.fillRoundedRect(a.x + artWidth - d / 2, y, d, d, d / 2, Color::LightGray);
    Atelier::cover(renderer, coverRect,
                   book.coverBmpPath.empty() ? "" : UITheme::getCoverThumbPath(book.coverBmpPath, artHeight),
                   book.title.c_str());
    const bool start = progress.unread;
    const int percent = start ? 0 : progress.percent;
    const auto now =
        renderer.truncatedText(SMALL_FONT_ID, percent < 0 ? tr(STR_NOW_READING) : tr(STR_READ_PROGRESS), right - text);
    renderer.drawText(SMALL_FONT_ID, text, mid - 75, now.c_str());
    if (percent >= 0) {
      char label[48];
      snprintf(label, sizeof(label), "%d%%", percent);
      renderer.drawText(ATELIER_SERIF_FONT_ID, text, mid - 39, label);
      Atelier::progress(renderer, Rect{text, mid + 32, right - text, 7}, percent);
      if (progress.total > 0)
        snprintf(label, sizeof(label), tr(STR_CHAPTER_PAGES), progress.page, progress.total);
      else if (start)
        snprintf(label, sizeof(label), "%s", tr(STR_READ_START));
      else
        label[0] = 0;
      renderer.drawText(SMALL_FONT_ID, text, mid + 48,
                        renderer.truncatedText(SMALL_FONT_ID, label, right - text).c_str());
    }
    const int font = Atelier::headingFont(renderer, book.title.c_str());
    int titleWidth;
    renderer.drawText(
        font, a.x, meta,
        renderer.truncatedText(font, book.title.c_str(), a.width, EpdFontFamily::REGULAR, &titleWidth).c_str());
    int authorWidth = 0;
    if (!book.author.empty()) {
      const auto author =
          renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), a.width, EpdFontFamily::ITALIC, &authorWidth);
      renderer.drawText(UI_10_FONT_ID, a.x, meta + 54, author.c_str(), true, EpdFontFamily::ITALIC);
    }

    const int textWidth = std::min(a.width, std::max(titleWidth, authorWidth));
    const int dotsLeft = a.x + std::max({a.width / 2, artWidth + 8, textWidth + 10});
    const int dotsBottom = bottom - 42;
    const int dotsTop = std::max(bottom - 172, mid + 72);
    if (right - dotsLeft >= a.width / 4) {
      Atelier::sectionDots(renderer, Rect{dotsLeft, dotsTop, right - dotsLeft, dotsBottom - dotsTop});
    } else {
      const int textBottom =
          book.author.empty() ? meta + renderer.getLineHeight(font) : meta + 54 + renderer.getLineHeight(UI_10_FONT_ID);
      Atelier::sectionDots(renderer,
                           Rect{a.x + a.width / 2, textBottom, a.width - a.width / 2, dotsBottom - textBottom});
    }
  } else {
    const int y = a.y + (bottom - a.y) / 3;
    if (y - a.y > 136) renderer.drawIcon(BookIcon, a.x + a.width / 2 - 16, y - 62, 32);
    const char* title = missing ? tr(STR_BOOK_GONE) : tr(STR_FIRST_BOOK);
    renderer.drawCenteredText(Atelier::headingFont(renderer, title), y, title);
    renderer.fillRect(a.x + a.width / 2 - 17, y + 62, 34, 3);
    UITheme::drawCenteredWrappedText(renderer, Rect{a.x, y + 72, a.width, 100}, UI_10_FONT_ID,
                                     missing ? tr(STR_MISSING_BOOK) : tr(STR_ADD_BOOKS), 3);
    Atelier::sectionDots(renderer, Rect{a.x, bottom - 144, a.width, 130});
  }
  const int n = getMenuItemCount();
  const UIIcon icons[] = {Book, Library, Settings};
  const char* labels[] = {tr(STR_READ_NOW), tr(STR_LIBRARY), tr(STR_SETTINGS_TITLE)};
  for (int i = 0; i < n; ++i) {
    const int k = i + 3 - n;
    Atelier::action(renderer, actionArea(renderer, n, i), icons[k], labels[k], showPrimaryFocus && i == selectorIndex);
  }
}

void HomeActivity::onRecentBookSelected(const std::string& path) {
  if (!Storage.exists(path.c_str())) {
    RenderLock lock;
    missing = true;
    recentBooks.clear();
    hasContinueReading = false;
    selectorIndex = 0;
    requestUpdate();
    return;
  }
  activityManager.goToReader(path);
}

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }

void HomeActivity::onOpdsBrowserOpen() { activityManager.goToBrowser(); }

void HomeActivity::onPluginsOpen() { activityManager.goToPlugins(); }
