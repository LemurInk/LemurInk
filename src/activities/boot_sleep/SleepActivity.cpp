#include "SleepActivity.h"

#include <BoardConfig.h>
#include <Epub.h>
#include <FontCacheManager.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>
#include <TrustedTime.h>
#include <Xtc.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "PocketInk.h"
#include "RecentBooksStore.h"
#include "activities/reader/ReaderUtils.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"
#include "images/MoonIcon.h"
#include "util/BookProgress.h"

namespace {
// Metalio: B/W sleep images use the full 0xF7 waveform instead of HALF (two
// 0xFC partials), matching the clean pass before absolute gray below.
#if FREEINK_DEVICE_METALIO_EINK4
constexpr auto kSleepClean = HalDisplay::FULL_REFRESH;
#else
constexpr auto kSleepClean = HalDisplay::HALF_REFRESH;
#endif

HalDisplay::GrayscaleMode sleepGrayscaleMode(const GfxRenderer& renderer) {
  return renderer.grayscaleCapabilities(HalDisplay::GrayscaleMode::Direct).supported()
             ? HalDisplay::GrayscaleMode::Direct
             : HalDisplay::GrayscaleMode::Absolute;
}

// Sleep images dither to the panel's own four gray levels (from its display
// driver, see setPanelGrayLevels), unless a cover filter is set. The legacy
// tuning they replace mapped mid grays, such as colored cover titles, to light
// gray.
bool useOriginalCoverThresholds(const GfxRenderer& renderer) {
  return renderer.grayscaleCapabilities(sleepGrayscaleMode(renderer)).supported() &&
         SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
}

struct BitmapPlacement {
  int x = 0;
  int y = 0;
  float cropX = 0.0f;
  float cropY = 0.0f;
};

BitmapPlacement calculateBitmapPlacement(const int bitmapWidth, const int bitmapHeight, const GfxRenderer& renderer) {
  BitmapPlacement placement;
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  if (bitmapWidth > pageWidth || bitmapHeight > pageHeight) {
    float ratio = static_cast<float>(bitmapWidth) / static_cast<float>(bitmapHeight);
    const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);

    if (ratio > screenRatio) {
      if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
        placement.cropX = 1.0f - (screenRatio / ratio);
        ratio = (1.0f - placement.cropX) * static_cast<float>(bitmapWidth) / static_cast<float>(bitmapHeight);
      }
      placement.x = 0;
      placement.y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
    } else {
      if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
        placement.cropY = 1.0f - (ratio / screenRatio);
        ratio = static_cast<float>(bitmapWidth) / ((1.0f - placement.cropY) * static_cast<float>(bitmapHeight));
      }
      placement.x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
      placement.y = 0;
    }
  } else {
    placement.x = (pageWidth - bitmapWidth) / 2;
    placement.y = (pageHeight - bitmapHeight) / 2;
  }

  return placement;
}

class BwFrameKeeper {
 public:
  BwFrameKeeper(GfxRenderer& renderer, const bool keep)
      : renderer(renderer), keep(keep), stored(!keep || renderer.storeBwBuffer()) {}
  ~BwFrameKeeper() {
    if (keep && stored) renderer.restoreBwBuffer();
  }
  bool ready() const { return stored; }
  BwFrameKeeper(const BwFrameKeeper&) = delete;
  BwFrameKeeper& operator=(const BwFrameKeeper&) = delete;

 private:
  GfxRenderer& renderer;
  const bool keep;
  const bool stored;
};

void releaseSdFontCachesForDecode(const GfxRenderer& renderer) {
  if (auto* fcm = renderer.getFontCacheManager()) {
    LOG_DBG("SLP", "Free heap before SD font cache release: %d bytes", ESP.getFreeHeap());
    fcm->releaseSdFontCaches();
    LOG_DBG("SLP", "Free heap before sleep image decode: %d bytes", ESP.getFreeHeap());
  }
}

constexpr StrId POCKETINK_WEEKDAYS[] = {StrId::STR_WEEKDAY_MONDAY, StrId::STR_WEEKDAY_TUESDAY,
                                        StrId::STR_WEEKDAY_WEDNESDAY, StrId::STR_WEEKDAY_THURSDAY,
                                        StrId::STR_WEEKDAY_FRIDAY, StrId::STR_WEEKDAY_SATURDAY,
                                        StrId::STR_WEEKDAY_SUNDAY};
constexpr StrId POCKETINK_MONTHS[] = {
    StrId::STR_MONTH_JANUARY, StrId::STR_MONTH_FEBRUARY, StrId::STR_MONTH_MARCH, StrId::STR_MONTH_APRIL,
    StrId::STR_MONTH_MAY, StrId::STR_MONTH_JUNE, StrId::STR_MONTH_JULY, StrId::STR_MONTH_AUGUST,
    StrId::STR_MONTH_SEPTEMBER, StrId::STR_MONTH_OCTOBER, StrId::STR_MONTH_NOVEMBER, StrId::STR_MONTH_DECEMBER};
constexpr int POCKETINK_COVER_HEIGHT = 160;

struct PocketInkSleepBook {
  std::string title;
  std::string author;
  std::string thumbnail;
  int progress = -1;
  bool present = false;
};

void drawPocketInkWaves(const GfxRenderer& renderer, const int left, const int right, const int top,
                        const int bottom) {
  const int width = right - left;
  if (width <= 0 || bottom <= top) return;
  constexpr float TAU = 6.28318530717958647692f;
  const int height = bottom - top;
  for (int x = left; x < right; ++x) {
    const float t = static_cast<float>(x - left) / width;
    const int lightY = top + height * 30 / 100 + static_cast<int>(std::sin(t * TAU) * 12.0f +
                                                                  std::sin(t * 2.5f * TAU) * 5.0f);
    renderer.fillRectDither(x, lightY, 1, bottom - lightY, Color::LightGray);
    const int darkY = top + height * 58 / 100 + static_cast<int>(std::sin(t * TAU + 1.1f) * 13.0f);
    renderer.fillRectDither(x, darkY, 1, bottom - darkY, Color::DarkGray);
  }
}

void drawPocketInkSleepContent(const GfxRenderer& renderer, const PocketInkSleepBook& book, const std::tm* date) {
  int safeTop, safeRight, safeBottom, safeLeft;
  renderer.getOrientedViewableTRBL(&safeTop, &safeRight, &safeBottom, &safeLeft);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int left = std::max(24, safeLeft + 16);
  const int right = pageWidth - std::max(24, safeRight + 16);
  const int top = std::max(24, safeTop + 16);
  const int width = right - left;
  const int cardTop = pageHeight * 54 / 100;
  const int cardHeight = 200;

  const int sun = std::min(82, width / 4);
  renderer.fillRoundedRect(right - sun - 18, top + 116, sun, sun, sun / 2, Color::LightGray);
  drawPocketInkWaves(renderer, left, right, top + 122, top + 222);
  drawPocketInkWaves(renderer, 0, pageWidth, cardTop + cardHeight + 24, pageHeight - 80);

  renderer.drawText(UI_12_FONT_ID, left, top, tr(STR_POCKETINK), true, EpdFontFamily::BOLD);
  renderer.fillRect(left, top + 52, 26, 2);
  if (date) {
    renderer.drawText(UI_12_FONT_ID, left, top + 82, I18N.get(POCKETINK_WEEKDAYS[(date->tm_wday + 6) % 7]));
    char day[3];
    snprintf(day, sizeof(day), "%d", date->tm_mday);
    int x = left;
    for (const char* digit = day; *digit; ++digit) {
      x += renderer.drawScaledCodepoint(ATELIER_TITLE_FONT_ID, static_cast<uint32_t>(*digit), EpdFontFamily::REGULAR, x,
                                        top + 224, 4 * 256);
    }
    char monthYear[64];
    snprintf(monthYear, sizeof(monthYear), "%s %d", I18N.get(POCKETINK_MONTHS[date->tm_mon]), date->tm_year + 1900);
    renderer.drawText(UI_12_FONT_ID, left, top + 268, monthYear);
  } else {
    renderer.drawText(UI_12_FONT_ID, left, top + 268, tr(STR_NOT_SET));
  }

  renderer.fillRoundedRect(left, cardTop, width, cardHeight, 12, Color::White);
  renderer.drawRoundedRect(left, cardTop, width, cardHeight, 2, 12, true);
  const int coverX = left + 16;
  const int coverY = cardTop + 20;
  const int coverWidth = 104;
  Atelier::cover(renderer, Rect{coverX, coverY, coverWidth, POCKETINK_COVER_HEIGHT}, book.thumbnail,
                 book.present ? book.title.c_str() : nullptr);
  const int textX = coverX + coverWidth + 20;
  const int textWidth = left + width - 16 - textX;
  if (book.present) renderer.drawText(SMALL_FONT_ID, textX, cardTop + 18, tr(STR_NOW_READING), true, EpdFontFamily::BOLD);
  const char* title = book.present ? book.title.c_str() : tr(STR_FIRST_BOOK);
  renderer.drawText(UI_12_FONT_ID, textX, cardTop + 56,
                    renderer.truncatedText(UI_12_FONT_ID, title, textWidth, EpdFontFamily::BOLD).c_str(), true,
                    EpdFontFamily::BOLD);
  if (!book.author.empty()) {
    renderer.drawText(UI_10_FONT_ID, textX, cardTop + 94,
                      renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textWidth).c_str());
  }
  if (book.progress >= 0) {
    char percent[8];
    snprintf(percent, sizeof(percent), "%d%%", book.progress);
    const int percentWidth = renderer.getTextWidth(UI_10_FONT_ID, percent);
    Atelier::progress(renderer, Rect{textX, cardTop + 148, textWidth - percentWidth - 12, 8}, book.progress);
    renderer.drawText(UI_10_FONT_ID, left + width - 16 - percentWidth, cardTop + 141, percent);
  }
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - std::max(48, safeBottom + 28), tr(STR_PRESS_POWER_TO_WAKE));
}

}  // namespace

void SleepActivity::onEnter() {
  Activity::onEnter();

  const bool renderQuickResume =
      SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME ||
      (fromTimeout &&
       SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT);

  if (renderQuickResume) {
    // Quick Resume keeps the current frame as-is, so the driver's inversion
    // state stays too: a night-mode page sleeps in night polarity, and the
    // moon icon inverts with it at transfer like any other draw.
    return renderLastScreenSleepScreen();
  }

  // This activity draws directly from onEnter (outside ActivityManager's
  // per-render polarity resolution), so clear any inversion left over from a
  // night-mode reader render.
  display.setInverted(false);

  if (APP_STATE.lastSleepFromReader) {
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
    GUI.drawPopup(renderer, tr(STR_ENTERING_SLEEP));
    renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  } else {
    GUI.drawPopup(renderer, tr(STR_ENTERING_SLEEP));
  }
  // Under the popup, before the sleep screen replaces it. Quick Resume keeps
  // its frame, so it never measures.
  if (gpio.isUsbConnected()) display.refreshVcom();

  if (SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::COVER) {
    return renderCoverSleepScreen();
  }
  return renderPocketInkSleepScreen();
}

// Sleep screens paint with kSleepClean: HALF, not
// the multi-flash GC waveform (0xF7) that FULL_REFRESH selects (#2471's blinking
// complaint), except on Metalio.
void SleepActivity::renderDefaultSleepScreen() const {
  renderBlankSleepScreen();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    Atelier::splash(renderer, Atelier::Splash::Sleep, tr(STR_GOOD_NIGHT));
  } else {
    pocketink::drawMark(renderer);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 70, tr(STR_POCKETINK), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 95, tr(STR_SLEEPING));
  }
  renderer.invertScreen();
  renderer.displayBuffer(kSleepClean);
}

void SleepActivity::renderPocketInkSleepScreen() const {
  PocketInkSleepBook book;
  const auto& recents = RECENT_BOOKS.getBooks();
  const RecentBook* recent = nullptr;
  if (APP_STATE.openEpubPath.empty() && !recents.empty()) {
    recent = &recents.front();
  } else {
    for (const auto& candidate : recents) {
      if (candidate.path == APP_STATE.openEpubPath) {
        recent = &candidate;
        break;
      }
    }
  }

  const std::string path = recent ? recent->path : APP_STATE.openEpubPath;
  book.present = !path.empty();
  if (recent) {
    book.title = recent->title;
    book.author = recent->author;
    book.thumbnail = UITheme::getCoverThumbPath(recent->coverBmpPath, POCKETINK_COVER_HEIGHT);
  }
  if (book.present) book.progress = savedBookProgress(path).percent;

  releaseSdFontCachesForDecode(renderer);
  const bool needMetadata = book.present && (book.title.empty() || book.author.empty());
  const bool needThumbnail = book.present && (book.thumbnail.empty() || !Storage.exists(book.thumbnail.c_str()));
  if (needMetadata || needThumbnail) {
    if (FsHelpers::hasReflowableBookExtension(path)) {
      Epub epub(path, "/.crosspoint");
      if (epub.load(true, true)) {
        if (book.title.empty()) book.title = epub.getTitle();
        if (book.author.empty()) book.author = epub.getAuthor();
        const int height = UITheme::coverThumbPixels(POCKETINK_COVER_HEIGHT);
        if (needThumbnail && epub.generateThumbBmp(height)) book.thumbnail = epub.getThumbBmpPath(height);
      }
    } else if (FsHelpers::hasXtcExtension(path)) {
      Xtc xtc(path, "/.crosspoint");
      if (xtc.load()) {
        if (book.title.empty()) book.title = xtc.getTitle();
        if (book.author.empty()) book.author = xtc.getAuthor();
        const int height = UITheme::coverThumbPixels(POCKETINK_COVER_HEIGHT);
        if (needThumbnail && xtc.generateThumbBmp(height)) book.thumbnail = xtc.getThumbBmpPath(height);
      }
    }
  }

  std::tm local{};
  const std::tm* date = nullptr;
  const auto epoch = trustedtime::trustedNow();
  if (epoch > 0) {
    const time_t now = static_cast<time_t>(epoch);
    if (localtime_r(&now, &local)) date = &local;
  }

  renderBlankSleepScreen();
  renderer.clearScreen();
#if CROSSPOINT_GRAY_UI
  const bool grayFrame = renderer.beginGrayFrame();
#endif
  drawPocketInkSleepContent(renderer, book, date);
  renderer.displayBuffer(kSleepClean);
#if CROSSPOINT_GRAY_UI
  if (grayFrame) renderer.endGrayFrame();
#endif
}

void SleepActivity::renderBitmapSleepScreen(const Bitmap& bitmap) const {
  [[maybe_unused]] const GfxRenderer::PhysicalScope physical(renderer);
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto placement = calculateBitmapPlacement(bitmap.getWidth(), bitmap.getHeight(), renderer);
  const int x = placement.x;
  const int y = placement.y;
  const float cropX = placement.cropX;
  const float cropY = placement.cropY;

  LOG_DBG("SLP", "bitmap %d x %d, screen %d x %d", bitmap.getWidth(), bitmap.getHeight(), pageWidth, pageHeight);
  LOG_DBG("SLP", "drawing to %d x %d", x, y);
  // Keep the popup visible through cover generation, then clean to white to prevent ghosting.
  renderBlankSleepScreen();
  renderer.clearScreen();

  const bool hasGreyscale =
      bitmap.hasGreyscale() && SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;

#if CROSSPOINT_GRAY_UI
  // A plain, unfiltered cover that has real gray data goes up in the panel's
  // 16 levels. Otherwise it is drawn in the four tones below.
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER) {
    if (renderer.displayGray16Bitmap(bitmap, x, y, pageWidth, pageHeight, cropX, cropY)) {
      drewGray16Image = true;
      return;
    }
    if (bitmap.rewindToData() != BmpReaderError::Ok) {
      renderer.displayBuffer(kSleepClean);
      return;
    }
  }
#endif

  if (!renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, cropX, cropY)) {
    renderer.displayBuffer(kSleepClean);
    return;
  }

  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
    renderer.invertScreen();
  }

  const bool absolute = hasGreyscale && renderer.grayscaleCapabilities(sleepGrayscaleMode(renderer)).supported();
  const BwFrameKeeper bwFrame(renderer, hasGreyscale && !absolute);
  if (!bwFrame.ready()) {
    renderer.displayBuffer(kSleepClean);
    return;
  }
  if (absolute) {
    if (!renderer.displayGrayscaleBase(sleepGrayscaleMode(renderer))) return;
  } else if (hasGreyscale) {
    // OEM grayscale pipeline base. Must stay HALF: the gray nudge LUT is
    // calibrated against the pixel state the single-pass HALF waveform leaves
    // behind. A FULL (GC) base parks pixels in a different charge state and
    // the differential nudge then lands unevenly (blotchy noise in gray areas).
    renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);
  } else {
    renderer.displayBuffer(kSleepClean);
  }

  if (hasGreyscale) {
    bool ready = true;
    for (const auto plane : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
      if (bitmap.rewindToData() != BmpReaderError::Ok) {
        ready = false;
        break;
      }
      renderer.clearScreen(absolute ? 0xFF : 0x00);
      renderer.setRenderMode(plane);
      if (!renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, cropX, cropY)) {
        ready = false;
        break;
      }
      if (plane == GfxRenderer::GRAYSCALE_LSB)
        renderer.copyGrayscaleLsbBuffers();
      else
        renderer.copyGrayscaleMsbBuffers();
    }
    if (ready)
      renderer.displayGrayBuffer();
    else
      LOG_ERR("SLP", "Incomplete grayscale image; keeping the current display");
    renderer.setRenderMode(GfxRenderer::BW);
  }
}

void SleepActivity::renderCoverSleepScreen() const {
  if (APP_STATE.openEpubPath.empty()) return renderDefaultSleepScreen();

  const bool originalThresholds = useOriginalCoverThresholds(renderer);
  std::string coverBmpPath;
  const bool cropped = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;

  if (FsHelpers::hasXtcExtension(APP_STATE.openEpubPath)) {
    Xtc lastXtc(APP_STATE.openEpubPath, "/.crosspoint");
    if (!lastXtc.load()) {
      LOG_ERR("SLP", "Failed to load last XTC");
      return renderDefaultSleepScreen();
    }
    if (!lastXtc.generateCoverBmp()) {
      LOG_ERR("SLP", "Failed to generate XTC cover bmp");
      return renderDefaultSleepScreen();
    }
    coverBmpPath = lastXtc.getCoverBmpPath();
  } else if (FsHelpers::hasReflowableBookExtension(APP_STATE.openEpubPath)) {
    Epub lastEpub(APP_STATE.openEpubPath, "/.crosspoint");
    // Skip loading css since we only need metadata here.
    if (!lastEpub.load(true, true)) {
      LOG_ERR("SLP", "Failed to load last book");
      return renderDefaultSleepScreen();
    }

    coverBmpPath = lastEpub.getCoverBmpPath(cropped, originalThresholds);
    if (!lastEpub.generateCoverBmp(cropped, originalThresholds) && !Storage.exists(coverBmpPath.c_str())) {
      LOG_ERR("SLP", "Failed to generate cover bmp");
      return renderDefaultSleepScreen();
    }
  } else {
    return renderDefaultSleepScreen();
  }

  HalFile file;
  if (Storage.openFileForRead("SLP", coverBmpPath, file)) {
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() == BmpReaderError::Ok) {
      LOG_DBG("SLP", "Rendering sleep cover: %s", coverBmpPath.c_str());
      return renderBitmapSleepScreen(bitmap);
    }
  }

  return renderDefaultSleepScreen();
}

void SleepActivity::renderLastScreenSleepScreen() const {
  int top, right, bottom, left;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  // Clear the rounded bottom corner too: how far its arc cuts in at the icon's bottom row.
  const int radius = BoardConfig::ACTIVE.bottomCornerRadius != 0 ? BoardConfig::ACTIVE.bottomCornerRadius
                                                                 : BoardConfig::ACTIVE.cornerRadius;
  const int d = std::max(0, radius - bottom);
  const int intrusion =
      radius > 0 ? static_cast<int>(std::ceil(radius - std::sqrt(static_cast<float>(radius * radius - d * d)))) : 0;
  renderer.drawImage(MoonIcon, std::max(left, intrusion), renderer.getScreenHeight() - bottom - MOONICON_HEIGHT,
                     MOONICON_WIDTH, MOONICON_HEIGHT);
  // Only the moon differs from the displayed frame, so a differential FAST
  // update adds it without the flashing clean pass (which sweeps the panel
  // through the inverse — a full white flash on a night-mode page).
  if (gpio.deviceIsX3()) {
    renderer.displayGrayscaleBase(HalDisplay::FAST_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

void SleepActivity::renderBlankSleepScreen() const {
  renderer.clearScreen();
  renderer.displayBuffer(kSleepClean);
}
