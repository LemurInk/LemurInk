#include "LyraTheme.h"

#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "RecentBooksStore.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/icons/blocks.h"
#include "components/icons/book.h"
#include "components/icons/bookmark.h"
#include "components/icons/cover.h"
#include "components/icons/folder.h"
#include "components/icons/hotspot.h"
#include "components/icons/lemur_sleep.h"
#include "components/icons/lemur_tail.h"
#include "components/icons/lemur_tail_base.h"
#include "components/icons/library.h"
#include "components/icons/listIcons.h"
#include "components/icons/pocketink_wordmark.h"
#include "components/icons/recent.h"
#include "components/icons/settings2.h"
#include "components/icons/settingsList.h"
#include "components/icons/transfer.h"
#include "components/icons/wifi.h"
#include "fontIds.h"

// Internal constants
namespace {
constexpr int hPaddingInSelection = 8;
constexpr int cornerRadius = 6;
constexpr int topHintButtonY = 345;
constexpr int mainMenuIconSize = 32;
int coverWidth = 0;

const uint8_t* iconForName(UIIcon icon) {
  switch (icon) {
    case UIIcon::Folder:
      return FolderIcon;
    case UIIcon::Book:
      return BookIcon;
    case UIIcon::Recent:
      return RecentIcon;
    case UIIcon::Settings:
      return Settings2Icon;
    case UIIcon::Transfer:
      return TransferIcon;
    case UIIcon::Library:
      return LibraryIcon;
    case UIIcon::Plugins:
      return BlocksIcon;
    case UIIcon::Wifi:
      return WifiIcon;
    case UIIcon::Hotspot:
      return HotspotIcon;
    case UIIcon::Bookmark:
      return BookmarkIcon;
    case UIIcon::Blocks:
      return BlocksIcon;
    default:
      return nullptr;
  }
}

// convert_icon.py packs bitmaps rotated 90° CCW; scale them without temporary buffers.
void drawScaledIcon(const GfxRenderer& r, const uint8_t* bitmap, int sourceWidth, int sourceHeight, Rect area,
                    Color color) {
  if (area.width <= 0 || area.height <= 0) return;
  const int sourceRowBytes = (sourceHeight + 7) / 8;
  const auto ink = [&](int x, int y) {
    const int sourceX = (2 * x + 1) * sourceWidth / (2 * area.width);
    const int sourceY = (2 * y + 1) * sourceHeight / (2 * area.height);
    return !(bitmap[(sourceWidth - 1 - sourceX) * sourceRowBytes + sourceY / 8] & (0x80 >> (sourceY % 8)));
  };
  for (int y = 0; y < area.height; ++y) {
    int start = -1;
    for (int x = 0; x <= area.width; ++x) {
      const bool plot = x < area.width && ink(x, y);
      if (plot && start < 0) start = x;
      if (!plot && start >= 0) {
        r.fillRectDither(area.x + start, area.y + y, x - start, 1, color);
        start = -1;
      }
    }
  }
}
}  // namespace

void LyraTheme::drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label, const char* rightLabel) const {
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    const int shift = std::clamp(Atelier::content(renderer, true).y + 50 - rect.y, 0, std::max(0, rect.height - 30));
    rect.y += shift;
    rect.height -= shift;
  }
  const int contentWidth = std::max(0, rect.width - LyraMetrics::values.contentSidePadding * 2);

  int labelWidth = contentWidth;
  if (rightLabel) {
    auto truncatedRightLabel = renderer.truncatedText(SMALL_FONT_ID, rightLabel, contentWidth, EpdFontFamily::REGULAR);
    const int rightLabelWidth = renderer.getTextWidth(SMALL_FONT_ID, truncatedRightLabel.c_str());
    renderer.drawText(SMALL_FONT_ID, rect.x + rect.width - LyraMetrics::values.contentSidePadding - rightLabelWidth,
                      rect.y + 7, truncatedRightLabel.c_str());
    labelWidth = std::max(0, contentWidth - rightLabelWidth - hPaddingInSelection);
  }

  if (labelWidth > 0) {
    auto truncatedLabel = renderer.truncatedText(UI_10_FONT_ID, label, labelWidth, EpdFontFamily::REGULAR);
    renderer.drawText(UI_10_FONT_ID, rect.x + LyraMetrics::values.contentSidePadding, rect.y + 6,
                      truncatedLabel.c_str(), true, EpdFontFamily::REGULAR);
  }

  renderer.drawLine(rect.x, rect.y + rect.height - 1, rect.x + rect.width - 1, rect.y + rect.height - 1, true);
}

void LyraTheme::drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                                const char* btn4) const {
  if (buttonHintsHidden()) {
    return;
  }

  const GfxRenderer::Orientation orig_orientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  const int pageHeight = renderer.getScreenHeight();
  constexpr int buttonWidth = 92;
  constexpr int smallButtonHeight = 15;
  constexpr int buttonHeight = LyraMetrics::values.buttonHintsHeight;
  constexpr int buttonY = LyraMetrics::values.buttonHintsHeight;  // Distance from bottom
  // Keyed to the portrait panel width: the 528-wide X3 gets more spacing than
  // the 480-wide boards (X4, X4 Pro, and the other 800x480 panels).
  constexpr int narrowButtonPositions[] = {40, 136, 252, 348};
  constexpr int wideButtonPositions[] = {57, 153, 283, 379};
  const int* buttonPositions = renderer.getScreenWidth() >= 528 ? wideButtonPositions : narrowButtonPositions;
  const char* labels[] = {btn1, btn2, btn3, btn4};
  const bool grayscale = renderer.getRenderMode() != GfxRenderer::BW && !renderer.grayPlanesAreAbsolute();

  for (int i = 0; i < 4; i++) {
    const int x = buttonPositions[i];
    if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
      renderer.fillRect(x, pageHeight - buttonY, buttonWidth, buttonHeight, grayscale);
      if (!grayscale && labels[i] && *labels[i])
        drawHintLabel(renderer, SMALL_FONT_ID, labels[i], x, buttonWidth, pageHeight - buttonY, buttonHeight);
      continue;
    }
    if (labels[i] != nullptr && labels[i][0] != '\0') {
      // Draw the filled background and border for a FULL-sized button
      renderer.fillRoundedRect(x, pageHeight - buttonY, buttonWidth, buttonHeight, cornerRadius,
                               grayscale ? Color::Black : Color::White);
      if (grayscale) continue;
      renderer.drawRoundedRect(x, pageHeight - buttonY, buttonWidth, buttonHeight, 1, cornerRadius, true, true, false,
                               false, true);
      drawHintLabel(renderer, SMALL_FONT_ID, labels[i], x, buttonWidth, pageHeight - buttonY, buttonHeight);
    } else {
      // Draw the filled background and border for a SMALL-sized button
      renderer.fillRoundedRect(x, pageHeight - smallButtonHeight, buttonWidth, smallButtonHeight, cornerRadius,
                               grayscale ? Color::Black : Color::White);
      if (grayscale) continue;
      renderer.drawRoundedRect(x, pageHeight - smallButtonHeight, buttonWidth, smallButtonHeight, 1, cornerRadius, true,
                               true, false, false, true);
    }
  }

  renderer.setOrientation(orig_orientation);
}

void LyraTheme::drawSideButtonHints(const GfxRenderer& renderer, const char* topBtn, const char* bottomBtn) const {
  if (gpio.hasTouch()) {
    return;
  }

  const int screenWidth = renderer.getScreenWidth();
  constexpr int buttonWidth = LyraMetrics::values.sideButtonHintsWidth;  // Width on screen (height when rotated)
  constexpr int buttonHeight = 78;                                       // Height on screen (width when rotated)
  constexpr int buttonMargin = 0;

  if (gpio.hasEdgeSideButtons()) {
    // Edge-button layout (X3, X4 Pro): Up on left side, Down on right side, positioned higher
    constexpr int x3ButtonY = 155;

    if (topBtn != nullptr && topBtn[0] != '\0') {
      renderer.drawRoundedRect(buttonMargin, x3ButtonY, buttonWidth, buttonHeight, 1, cornerRadius, false, true, false,
                               true, true);
      const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, topBtn);
      renderer.drawTextRotated90CW(SMALL_FONT_ID, buttonMargin, x3ButtonY + (buttonHeight + textWidth) / 2, topBtn);
    }

    if (bottomBtn != nullptr && bottomBtn[0] != '\0') {
      const int rightX = screenWidth - buttonWidth;
      renderer.drawRoundedRect(rightX, x3ButtonY, buttonWidth, buttonHeight, 1, cornerRadius, true, false, true, false,
                               true);
      const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, bottomBtn);
      renderer.drawTextRotated90CW(SMALL_FONT_ID, rightX, x3ButtonY + (buttonHeight + textWidth) / 2, bottomBtn);
    }
  } else {
    // X4 layout: Both buttons stacked on right side
    const char* labels[] = {topBtn, bottomBtn};
    const int x = screenWidth - buttonWidth;

    if (topBtn != nullptr && topBtn[0] != '\0') {
      renderer.drawRoundedRect(x, topHintButtonY, buttonWidth, buttonHeight, 1, cornerRadius, true, false, true, false,
                               true);
    }

    if (bottomBtn != nullptr && bottomBtn[0] != '\0') {
      renderer.drawRoundedRect(x, topHintButtonY + buttonHeight + 5, buttonWidth, buttonHeight, 1, cornerRadius, true,
                               false, true, false, true);
    }

    for (int i = 0; i < 2; i++) {
      if (labels[i] != nullptr && labels[i][0] != '\0') {
        const int y = topHintButtonY + (i * buttonHeight) + 5;
        const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, labels[i]);
        renderer.drawTextRotated90CW(SMALL_FONT_ID, x, y + (buttonHeight + textWidth) / 2, labels[i]);
      }
    }
  }
}

void LyraTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                    const int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                    bool& bufferRestored, std::function<bool()> storeCoverBuffer, int progress) const {
  const int tileWidth = rect.width - 2 * LyraMetrics::values.contentSidePadding;
  const int tileHeight = rect.height;
  const int tileY = rect.y;
  const bool hasContinueReading = !recentBooks.empty();
  if (coverWidth == 0) {
    coverWidth = LyraMetrics::values.homeCoverHeight * 0.6;
  }

  // Draw book card regardless, fill with message based on `hasContinueReading`
  // Draw cover image as background if available (inside the box)
  // Only load from SD on first render, then use stored buffer
  if (hasContinueReading) {
    RecentBook book = recentBooks[0];
    if (!coverRendered) {
      std::string coverPath = book.coverBmpPath;
      bool hasCover = true;
      int tileX = rect.x + LyraMetrics::values.contentSidePadding;
      if (coverPath.empty()) {
        hasCover = false;
      } else {
        const std::string coverBmpPath = UITheme::getCoverThumbPath(coverPath, LyraMetrics::values.homeCoverHeight);

        // First time: load cover from SD and render
        HalFile file;
        if (Storage.openFileForRead("HOME", coverBmpPath, file)) {
          Bitmap bitmap(file);
          if (bitmap.parseHeaders() == BmpReaderError::Ok) {
            coverWidth = renderer.bitmapWidth(bitmap);
            // Narrow covers come out taller than the slot; fill 1:1 and crop
            // vertically instead of rescaling the dither.
            drawCoverThumbFill(renderer, bitmap,
                               Rect{tileX + hPaddingInSelection, tileY + hPaddingInSelection, coverWidth,
                                    LyraMetrics::values.homeCoverHeight});
          } else {
            hasCover = false;
          }
          file.close();
        }
      }

      // Draw either way
      renderer.drawRect(tileX + hPaddingInSelection, tileY + hPaddingInSelection, coverWidth,
                        LyraMetrics::values.homeCoverHeight, true);

      if (!hasCover) {
        drawCoverPlaceholder(renderer, Rect{tileX + hPaddingInSelection, tileY + hPaddingInSelection, coverWidth,
                                            LyraMetrics::values.homeCoverHeight});
      }

      coverBufferStored = storeCoverBuffer();
      coverRendered = coverBufferStored;  // Only consider it rendered if we successfully stored the buffer
    }

    bool bookSelected = (selectorIndex == 0);

    int tileX = rect.x + LyraMetrics::values.contentSidePadding;
    int textWidth = tileWidth - 2 * hPaddingInSelection - LyraMetrics::values.verticalSpacing - coverWidth;

    if (bookSelected) {
      // Draw selection box
      renderer.fillRoundedRect(tileX, tileY, tileWidth, hPaddingInSelection, cornerRadius, true, true, false, false,
                               Color::LightGray);
      renderer.fillRectDither(tileX, tileY + hPaddingInSelection, hPaddingInSelection,
                              LyraMetrics::values.homeCoverHeight, Color::LightGray);
      renderer.fillRectDither(tileX + hPaddingInSelection + coverWidth, tileY + hPaddingInSelection,
                              tileWidth - hPaddingInSelection - coverWidth, LyraMetrics::values.homeCoverHeight,
                              Color::LightGray);
      renderer.fillRoundedRect(tileX, tileY + LyraMetrics::values.homeCoverHeight + hPaddingInSelection, tileWidth,
                               hPaddingInSelection, cornerRadius, false, false, true, true, Color::LightGray);
    }

    auto titleLines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), textWidth, 3, EpdFontFamily::BOLD);

    auto author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textWidth);
    const int titleLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
    const int smallLineHeight = renderer.getLineHeight(UI_10_FONT_ID);
    const int titleBlockHeight = titleLineHeight * static_cast<int>(titleLines.size());
    const int authorHeight = book.author.empty() ? 0 : smallLineHeight * 3 / 2;
    constexpr int progressGap = 12;
    // The progress row of the cover grid's book card: the percentage, then
    // the bar on the same line.
    constexpr int labelGap = 8;
    constexpr int barHeight = 6;
    const bool showProgress = progress >= 0 && textWidth > renderer.getTextWidth(UI_10_FONT_ID, "100%") + labelGap;
    const int progressHeight = showProgress ? progressGap + smallLineHeight : 0;
    const int totalBlockHeight = titleBlockHeight + authorHeight + progressHeight;
    int titleY = tileY + tileHeight / 2 - totalBlockHeight / 2;
    const int textX = tileX + hPaddingInSelection + coverWidth + LyraMetrics::values.verticalSpacing;
    for (const auto& line : titleLines) {
      renderer.drawText(UI_12_FONT_ID, textX, titleY, line.c_str(), true, EpdFontFamily::BOLD);
      titleY += titleLineHeight;
    }
    if (!book.author.empty()) {
      titleY += smallLineHeight / 2;
      renderer.drawText(UI_10_FONT_ID, textX, titleY, author.c_str(), true);
      titleY += smallLineHeight;
    }
    if (showProgress) {
      const int progressY = titleY + progressGap;
      char label[12];
      snprintf(label, sizeof(label), "%d%%", progress);
      renderer.drawText(UI_10_FONT_ID, textX, progressY, label, true);
      const int barX = textX + renderer.getTextWidth(UI_10_FONT_ID, label) + labelGap;
      const int barY = progressY + (smallLineHeight - barHeight) / 2;
      // Its gray track would vanish on the selection box's gray, so a selected
      // tile gets a white one.
      namespace fui = freeink::ui;
      fui::GfxRendererFrame<1> ui(renderer, UI_10_FONT_ID);
      fui::ProgressBarProps bar;
      bar.value = progress;
      bar.track = bookSelected ? fui::Paint::solid(fui::Color::White) : fui::Paint::dither(fui::Color::LightGray);
      fui::progressBar(ui.frame,
                       fui::Rect{static_cast<int16_t>(barX), static_cast<int16_t>(barY),
                                 static_cast<int16_t>(textX + textWidth - barX), static_cast<int16_t>(barHeight)},
                       bar);
    }
  } else {
    drawEmptyRecents(renderer, rect);
  }
}

void LyraTheme::drawEmptyRecents(const GfxRenderer& renderer, const Rect rect) const {
  constexpr int padding = 48;
  renderer.drawText(UI_12_FONT_ID, rect.x + padding,
                    rect.y + rect.height / 2 - renderer.getLineHeight(UI_12_FONT_ID) - 2, tr(STR_NO_OPEN_BOOK), true,
                    EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, rect.x + padding, rect.y + rect.height / 2 + 2, tr(STR_START_READING), true);
}

void LyraTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                               const std::function<std::string(int index)>& buttonLabel,
                               const std::function<UIIcon(int index)>& rowIcon) const {
  for (int i = 0; i < buttonCount; ++i) {
    int tileWidth = rect.width - LyraMetrics::values.contentSidePadding * 2;
    Rect tileRect = Rect{rect.x + LyraMetrics::values.contentSidePadding,
                         rect.y + i * (LyraMetrics::values.menuRowHeight + LyraMetrics::values.menuSpacing), tileWidth,
                         LyraMetrics::values.menuRowHeight};

    const bool selected = selectedIndex == i;

    if (selected) {
      renderer.fillRoundedRect(tileRect.x, tileRect.y, tileRect.width, tileRect.height, cornerRadius, Color::LightGray);
    }

    std::string labelStr = buttonLabel(i);
    const char* label = labelStr.c_str();
    int textX = tileRect.x + 16;
    const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
    const int textY = tileRect.y + (LyraMetrics::values.menuRowHeight - lineHeight) / 2;

    if (rowIcon != nullptr) {
      UIIcon icon = rowIcon(i);
      const uint8_t* iconBitmap = iconForName(icon);
      if (iconBitmap != nullptr) {
        renderer.drawIcon(iconBitmap, textX, textY, mainMenuIconSize);
        textX += mainMenuIconSize + hPaddingInSelection + 2;
      }
    }

    if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
      const int x = tileRect.x + tileWidth - 22, y = tileRect.y + tileRect.height / 2;
      renderer.drawLine(x, y - 9, x + 9, y, 2, true);
      renderer.drawLine(x, y + 9, x + 9, y, 2, true);
      renderer.fillRect(tileRect.x + 10, tileRect.y + tileRect.height + 2, tileWidth - 20, 1, Color::DarkGray);
      labelStr = renderer.truncatedText(UI_12_FONT_ID, label, x - textX - 10);
      label = labelStr.c_str();
    }
    renderer.drawText(UI_12_FONT_ID, textX, textY, label, true);
  }
}

void LyraTheme::drawHeader(const GfxRenderer& r, Rect rect, const char* title, const char* subtitle,
                           bool backButton) const {
  if (SETTINGS.uiTheme != CrossPointSettings::LYRA || !title) {
    BaseTheme::drawHeader(r, rect, title, subtitle, backButton);
    return;
  }
  Atelier::header(r, title, backButton && gpio.hasTouch(), subtitle);
}

namespace Atelier {
int headingFont(const GfxRenderer& r, const char* text) {
  const auto& fonts = r.getFontMap();
  const auto face = fonts.find(ATELIER_SERIF_FONT_ID);
  if (face == fonts.end()) return UI_12_FONT_ID;
  auto cursor = reinterpret_cast<const unsigned char*>(text);
  while (const auto cp = utf8NextCodepoint(&cursor)) {
    if (cp >= 0x80 && !face->second.hasCodepoint(cp)) return UI_12_FONT_ID;
  }
  return ATELIER_SERIF_FONT_ID;
}

Rect content(const GfxRenderer& r, bool hints) {
  Rect a = UITheme::getInstance().getScreenSafeArea(r, hints, false);
  const int pad = std::max(4, 22 - a.x);
  return Rect{a.x + pad, a.y + STATUS, a.width - 2 * pad, a.height - STATUS};
}

void status(const GfxRenderer& r, const char* chapter, bool reading, bool hints) {
  const auto a = content(r, hints);
  const int y = a.y - STATUS;
  const auto sb = SETTINGS.statusBarSpec();
  if (!reading || sb.showBattery) {
    GUI.drawBatteryLeft(
        r, Rect{a.x, y, LyraMetrics::values.batteryWidth, LyraMetrics::values.batteryHeight},
        reading ? sb.showBatteryPercent : SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_ALWAYS, !reading);
  }
  char time[16];
  if ((reading ? sb.showsClock() : SETTINGS.clockShowInHeader) && halClock.isAvailable() &&
      halClock.formatTime(time, sizeof(time), reading ? sb.clock12h : SETTINGS.clockFormat == 1)) {
    UITheme::drawCenteredText(r, a, reading ? SMALL_FONT_ID : UI_10_FONT_ID, y, time, true,
                              reading ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
  }
  if (chapter && *chapter) {
    const auto text = r.truncatedText(SMALL_FONT_ID, chapter, a.width / 2 - 78);
    r.drawText(SMALL_FONT_ID, a.x + a.width - r.getTextWidth(SMALL_FONT_ID, text.c_str()), y, text.c_str());
  }
  r.drawLine(a.x, a.y - 2, a.x + a.width - 1, a.y - 2);
}

void header(const GfxRenderer& r, const char* title, bool touch, const char* subtitle, int height) {
  status(r, subtitle, false, true);
  auto a = content(r, true);
  if (height == LIST_HEADER) {
    a.x -= 4;
    a.width += 8;
  }
  HeaderBackTapTarget::clear();
  if (touch) {
    HeaderBackTapTarget::set(a.x - 6, a.y, 48, 62);
    r.drawLine(a.x, a.y + 25, a.x + 26, a.y + 25, 3, true);
    r.drawLine(a.x + 12, a.y + 13, a.x, a.y + 25, 3, true);
    r.drawLine(a.x, a.y + 25, a.x + 12, a.y + 37, 3, true);
  }
  const int inset = touch ? 42 : 0;
  int font = headingFont(r, title);
  if (r.getTextWidth(font, title) > a.width - inset) font = UI_12_FONT_ID;
  if (height == LIST_HEADER) {
    for (int x = a.x; x < a.x + a.width; x += 4) r.drawPixel(x, a.y + height);
  } else
    r.drawLine(a.x, a.y + height, a.x + a.width - 1, a.y + height);
  r.drawText(font, a.x + inset, a.y + (50 - r.getLineHeight(font)) / 2,
             r.truncatedText(font, title, a.width - inset).c_str());
}

void wordmark(const GfxRenderer& r, int x, int center, int width) {
  const int height = width * 80 / 312;
  drawScaledIcon(r, Pocketink_wordmarkIcon, 312, 80, Rect{x, center - height / 2, width, height}, Color::Black);
}

void sleepingLemur(const GfxRenderer& r, Rect a) { drawScaledIcon(r, Lemur_sleepIcon, 280, 150, a, Color::Black); }

void sectionDots(const GfxRenderer& r, Rect a) {
  constexpr int sourceWidth = 222;
  constexpr int sourceHeight = 82;
  const int width = std::min({a.width, a.height * sourceWidth / sourceHeight, sourceWidth});
  if (width <= 0) return;
  const int height = width * sourceHeight / sourceWidth;
  int safeTop, safeRight, safeBottom, safeLeft;
  r.getOrientedViewableTRBL(&safeTop, &safeRight, &safeBottom, &safeLeft);
  const int right = std::min(r.getScreenWidth() - safeRight, a.x + a.width + 28);
  const Rect tail{right - width, a.y + a.height - height, width, height};
  drawScaledIcon(r, Lemur_tail_baseIcon, sourceWidth, sourceHeight, tail, Color::LightGray);
  drawScaledIcon(r, Lemur_tailIcon, sourceWidth, sourceHeight, tail, Color::DarkGray);
}

int sectionHeader(const GfxRenderer& r, Rect a, const char* title, int titleWidth, bool back, bool tail) {
  status(r, nullptr, false, true);
  const int height = a.height < 580 ? 102 : 128;
  const int dotsTop = a.height < 580 ? 84 : 62;
  const int bottomPadding = a.height < 580 ? 2 : 14;
  if (tail)
    sectionDots(r, Rect{a.x + a.width / 2, a.y + dotsTop, a.width - a.width / 2, height - dotsTop - bottomPadding});
  int font = headingFont(r, title);
  const int y = a.y + (height - 102) / 2;
  const int inset = back && gpio.hasTouch() ? 42 : 0;
  if (inset) {
    HeaderBackTapTarget::set(a.x - 6, a.y, 48, 64);
    r.drawLine(a.x, y + 25, a.x + 26, y + 25, 3, true);
    r.drawLine(a.x + 12, y + 13, a.x, y + 25, 3, true);
    r.drawLine(a.x, y + 25, a.x + 12, y + 37, 3, true);
  }
  if (r.getTextWidth(font, title) > titleWidth - inset) font = UI_12_FONT_ID;
  r.drawText(font, a.x + inset, y + (50 - r.getLineHeight(font)) / 2,
             r.truncatedText(font, title, titleWidth - inset).c_str());
  r.fillRect(a.x, a.y + height - 34, 34, 4);
  return a.y + height;
}

void splash(const GfxRenderer& r, Splash kind, const char* message) {
  const int w = r.getScreenWidth(), h = r.getScreenHeight();
  const int mid = w / 2, logo = h * 45 / 100;
  const int radius = h / 12;
  const bool sleep = kind == Splash::Sleep;
  const auto safe = UITheme::getContentArea(r);
  const int dotsWidth = safe.width * 2 / 5;
  const int dotsHeight = safe.height / 4;
  sectionDots(
      r, Rect{safe.x + safe.width - dotsWidth, safe.y + safe.height - dotsHeight - 10, dotsWidth - 10, dotsHeight});
  r.fillRoundedRect(mid - radius, h / 6, 2 * radius, 2 * radius, radius, sleep ? Color::Black : Color::LightGray);
  if (sleep) r.fillRoundedRect(mid - radius / 2, h / 6 - radius / 2, 2 * radius, 2 * radius, radius, Color::White);
  const int width = std::min(312, w * 2 / 3);
  wordmark(r, mid - width / 2, logo, width);
  r.fillRect(mid - 17, logo + 50, 34, 3);
  if (kind == Splash::NoCard) r.drawCenteredText(UI_12_FONT_ID, logo + 56, tr(STR_CARD_MISSING));
  UITheme::drawCenteredWrappedText(r, Rect{22, logo + (kind == Splash::NoCard ? 86 : 56), w - 44, 80}, UI_10_FONT_ID,
                                   message, 2, true, EpdFontFamily::ITALIC);
  char time[16];
  if (sleep && halClock.isAvailable() && halClock.formatTime(time, sizeof(time), SETTINGS.clockFormat == 1))
    r.drawCenteredText(SMALL_FONT_ID, h - 68, time);
}

void footerDots(const GfxRenderer& r) {
  const auto area = content(r, true);
  sectionDots(r, Rect{area.x, area.y + area.height - 135, area.width, 130});
}

int homeCoverHeight(const GfxRenderer& r) {
  const auto a = content(r);
  return std::min(a.width * 4 / 5, a.height - ACTION_HEIGHT - 188);
}

void dim(const GfxRenderer& r) {
  for (int y = 0; y < r.getScreenHeight(); y += 2) {
    for (int x = y % 4; x < r.getScreenWidth(); x += 4) r.drawPixel(x, y);
  }
}

Rect syncNotice(const GfxRenderer& r, const char* heading, const char* detail, const char* action) {
  namespace fui = freeink::ui;
  const auto a = content(r, true);
  const int mid = a.x + a.width / 2;
  const int y = a.y + a.height / 3;
  const Rect button{a.x + 2, a.y + a.height - 76, a.width - 4, 56};
  fui::GfxRendererTarget target(r);
  target.bitmap({int16_t(mid - 24), int16_t(y - 90), 48, 48}, fui::bitmapFromIcon(icon_cloud_32),
                fui::BitmapMode::Contain);
  UITheme::drawCenteredWrappedText(r, Rect{a.x, y - 32, a.width, 88}, headingFont(r, heading), heading, 2, true,
                                   EpdFontFamily::BOLD);
  r.drawLine(mid - 18, y + 66, mid + 18, y + 66, 3, true);
  const int dotsTop = button.y - 150;
  UITheme::drawCenteredWrappedText(r, Rect{a.x + 12, y + 78, a.width - 24, dotsTop - y - 78}, UI_10_FONT_ID, detail, 3);
  sectionDots(r, Rect{a.x, dotsTop, a.width, 126});
  primaryButton(r, button, action);
  return button;
}

void choiceButton(const GfxRenderer& r, Rect a, const char* label, bool filled) {
  if (filled) {
    primaryButton(r, a, label);
  } else {
    r.drawRoundedRect(a.x, a.y, a.width, a.height, 2, a.height / 2, true);
    UITheme::drawCenteredWrappedText(r, a, UI_10_FONT_ID, label, 1, true, EpdFontFamily::BOLD);
  }
}

void primaryButton(const GfxRenderer& r, Rect a, const char* label) {
  r.fillRoundedRect(a.x, a.y, a.width, a.height, a.height / 2, Color::Black);
  UITheme::drawCenteredWrappedText(r, a, UI_10_FONT_ID, label, 1, false, EpdFontFamily::BOLD);
}

void action(const GfxRenderer& r, Rect a, UIIcon icon, const char* label, bool focused) {
  namespace fui = freeink::ui;
  const int mid = a.x + a.width / 2;
  const int left = mid - ICON / 2;
  const int top = a.y + 16;
  if (icon == Book || icon == Settings) {
    fui::GfxRendererTarget target(r);
    const auto& glyph = icon == Book ? icon_book_open_32 : icon_settings_32;
    target.bitmap({int16_t(left), int16_t(top), ICON, ICON}, fui::bitmapFromIcon(glyph), fui::BitmapMode::Center);
  } else if (const auto* bitmap = iconForName(icon)) {
    r.drawIcon(bitmap, left, top, ICON);
  }
  const auto text = r.truncatedText(UI_10_FONT_ID, label, a.width - 12, EpdFontFamily::BOLD);
  const int width = r.getTextWidth(UI_10_FONT_ID, text.c_str(), EpdFontFamily::BOLD);
  r.drawText(UI_10_FONT_ID, mid - width / 2, a.y + ICON + 24, text.c_str(), true, EpdFontFamily::BOLD);
  if (focused) r.fillRect(mid - width / 2, a.y + a.height - 12, width, 4);
}

void progress(const GfxRenderer& r, Rect a, int percent, bool tailStripes) {
  if (percent < 0 || a.width <= 0) return;
  r.fillRectDither(a.x, a.y, a.width, a.height, Color::LightGray);
  const bool vertical = a.height > a.width;
  const int filled = (vertical ? a.height : a.width) * percent / 100;
  if (vertical)
    r.fillRect(a.x, a.y, a.width, filled);
  else
    r.fillRect(a.x, a.y, filled, a.height);
  if (!tailStripes) return;
  for (int offset = 8; offset < filled; offset += 16) {
    const int band = std::min(5, filled - offset);
    if (vertical)
      r.fillRect(a.x, a.y + offset, a.width, band, false);
    else
      r.fillRect(a.x + offset, a.y, band, a.height, false);
  }
}

int shelfTitle(const GfxRenderer& r, Rect line, const char* title, int font) {
  namespace fui = freeink::ui;
  fui::GfxRendererTarget target(r);
  target.setFont(fui::GfxRendererTarget::FONT_TITLE, font);
  // FreeInkUI wraps into fixed scratch space. Keep the shelf's tighter line spacing.
  fui::TextStyle style;
  style.font = fui::GfxRendererTarget::FONT_TITLE;
  style.maxLines = 2;
  fui::layoutText(target, {0, 0, int16_t(line.width), 1}, title, style, [&](const char* text, fui::Rect) {
    r.drawText(font, line.x, line.y, text);
    line.y += line.height;
  });
  return line.y;
}

void cover(const GfxRenderer& r, Rect a, const std::string& thumbnail, const char* title) {
  HalFile file;
  if (!thumbnail.empty() && Storage.openFileForRead("COVER", thumbnail, file)) {
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() == BmpReaderError::Ok && r.drawBitmap(bitmap, a.x, a.y, a.width, a.height)) return;
  }
  if (title) {
    r.fillRect(a.x, a.y, a.width, a.height, false);
    r.drawRoundedRect(a.x, a.y, a.width, a.height, 1, 3, true);
    const bool large = a.width >= 190;
    const int font = large                                            ? headingFont(r, title)
                     : headingFont(r, title) == ATELIER_SERIF_FONT_ID ? ATELIER_CAPTION_FONT_ID
                                                                      : SMALL_FONT_ID;
    const int inset = large ? 14 : 5;
    const int titleBottom =
        shelfTitle(r, Rect{a.x + inset, a.y + inset, a.width - 2 * inset, large ? 45 : 21}, title, font);
    r.fillRectDither(a.x + inset, std::min(a.y + a.height - 10, titleBottom + (large ? 12 : 6)), large ? 38 : 22, 2,
                     Color::LightGray);
    return;
  }
  r.fillRectDither(a.x, a.y, a.width, a.height, Color::LightGray);
  r.drawRect(a.x, a.y, a.width, a.height, true);
  r.fillRect(a.x + 6, a.y, 2, a.height);
  r.fillRect(a.x + (a.width - ICON) / 2 - 4, a.y + (a.height - ICON) / 2 - 4, ICON + 8, ICON + 8, false);
  r.drawIcon(BookIcon, a.x + (a.width - ICON) / 2, a.y + (a.height - ICON) / 2, ICON);
}
}  // namespace Atelier
