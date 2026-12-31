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
#include "components/icons/library.h"
#include "components/icons/listIcons.h"
#include "components/icons/recent.h"
#include "components/icons/settings2.h"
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
}  // namespace

void LyraTheme::drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label, const char* rightLabel) const {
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

    renderer.drawText(UI_12_FONT_ID, textX, textY, label, true);
  }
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
  const int pad = LyraMetrics::values.contentSidePadding;
  return Rect{a.x + pad, a.y + STATUS, a.width - 2 * pad, a.height - STATUS};
}

void status(const GfxRenderer& r, const char* chapter, bool reading, bool hints) {
  const auto a = content(r, hints);
  const int y = a.y - STATUS + 5;
  const auto sb = SETTINGS.statusBarSpec();
  if (!reading || sb.showBattery) {
    GUI.drawBatteryLeft(
        r, Rect{a.x, y, LyraMetrics::values.batteryWidth, LyraMetrics::values.batteryHeight},
        reading ? sb.showBatteryPercent : SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_ALWAYS);
  }
  char time[16];
  if ((reading ? sb.showsClock() : SETTINGS.clockShowInHeader) && halClock.isAvailable() &&
      halClock.formatTime(time, sizeof(time), reading ? sb.clock12h : SETTINGS.clockFormat == 1)) {
    UITheme::drawCenteredText(r, a, SMALL_FONT_ID, y, time);
  }
  if (chapter && *chapter) {
    const auto text = r.truncatedText(SMALL_FONT_ID, chapter, a.width / 2 - 60);
    r.drawText(SMALL_FONT_ID, a.x + a.width - r.getTextWidth(SMALL_FONT_ID, text.c_str()), y, text.c_str());
  }
  r.drawLine(a.x, a.y - 2, a.x + a.width - 1, a.y - 2);
}

void header(const GfxRenderer& r, const char* title, bool touch) {
  status(r, nullptr, false, true);
  const auto a = content(r, true);
  if (touch) {
    HeaderBackTapTarget::set(a.x - 10, a.y, 44, 48);
    r.drawLine(a.x + 14, a.y + 12, a.x + 3, a.y + 24, 3, true);
    r.drawLine(a.x + 3, a.y + 24, a.x + 14, a.y + 36, 3, true);
  }
  const int inset = touch ? 34 : 0;
  const int font = headingFont(r, title);
  r.drawText(font, a.x + inset, a.y, r.truncatedText(font, title, a.width - inset).c_str());
}

void settingsRows(freeink::ui::ListProps& props, bool touch) {
  namespace fui = freeink::ui;
  props.rowGap = 0;
  props.separatorPaint = fui::Paint::dither(fui::Color::DarkGray);
  props.rowStyles.explicitlySet = true;
  props.selectionMarker = fui::SelectionMarker::Underline;
  props.underlineFitsText = true;
  props.markerThickness = touch ? 2 : 5;
}

void sectionWaves(const GfxRenderer& r, Rect a) {
  // Heights of the three wave edges as percentages of the band, left to right.
  static constexpr uint8_t heights[][17] = {{0, 2, 8, 17, 29, 42, 55, 65, 69, 67, 67, 71, 79, 88, 95, 99, 100},
                                            {0, 1, 5, 11, 19, 28, 38, 46, 51, 52, 51, 54, 60, 68, 76, 80, 81},
                                            {0, 0, 2, 6, 11, 17, 23, 28, 32, 35, 35, 36, 40, 47, 55, 61, 63}};
  for (int x = 0; x < a.width; ++x) {
    const int step = x * 16 / a.width;
    const int t = x * 16 % a.width;
    int edge[3];
    for (int i = 0; i < 3; ++i) {
      const auto* h = heights[i];
      edge[i] = a.height * ((a.width - t) * h[step] + t * h[step + 1]) / (100 * a.width);
    }
    for (int y = 0; y < edge[0]; ++y) {
      const bool dot = (x % 4 == 0 && y % 4 == 0) || (y < edge[1] && x % 4 == 2 && y % 4 == 2) ||
                       (y < edge[2] && x % 2 == 0 && y % 2 == 0);
      if (dot) r.drawPixel(a.x + x, a.y + a.height - 1 - y);
    }
  }
}

int sectionHeader(const GfxRenderer& r, Rect a, const char* title, int titleWidth) {
  status(r, nullptr, false, true);
  const int height = a.height < 580 ? 102 : 128;
  const int start = a.width / 9;
  const int right = a.x + a.width + LyraMetrics::values.contentSidePadding;
  sectionWaves(r, Rect{a.x + start, a.y + 12, right - a.x - start, height - 12});
  const int font = headingFont(r, title);
  r.drawText(font, a.x, a.y + (height - 102) / 2, r.truncatedText(font, title, titleWidth).c_str());
  return a.y + height;
}

void waves(const GfxRenderer& r, Rect a) {
  if (a.height < 12) return;
  // Three overlapping curves, stippled directly into the current framebuffer.
  for (int x = 0; x < a.width; ++x) {
    const int t = x * 256 / a.width;
    const int slope = t * t * (768 - 2 * t) / 65536;
    const int crest = a.height * (255 - slope * 3 / 4) / 320;
    for (int y = crest; y < a.height; ++y) {
      const int depth = (y - crest) * 8 / a.height;
      if (depth >= 3 ? ((x + y) % 2 == 0) : depth >= 1 ? (x % 2 == 0 && y % 2 == 0) : (x % 4 == 0 && y % 2 == 0))
        r.drawPixel(a.x + x, a.y + y);
    }
  }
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

void progress(const GfxRenderer& r, Rect a, int percent) {
  if (percent < 0 || a.width <= 0) return;
  r.fillRectDither(a.x, a.y, a.width, a.height, Color::LightGray);
  if (a.height > a.width)
    r.fillRect(a.x, a.y, a.width, a.height * percent / 100);
  else
    r.fillRect(a.x, a.y, a.width * percent / 100, a.height);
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
    sectionWaves(r, Rect{a.x, a.y + a.height / 2, a.width, a.height - a.height / 2});
    r.drawRoundedRect(a.x, a.y, a.width, a.height, 1, 3, true);
    const int font = headingFont(r, title) == ATELIER_SERIF_FONT_ID ? ATELIER_CAPTION_FONT_ID : SMALL_FONT_ID;
    shelfTitle(r, Rect{a.x + 5, a.y + 5, a.width - 10, 21}, title, font);
    return;
  }
  r.fillRectDither(a.x, a.y, a.width, a.height, Color::LightGray);
  r.drawRect(a.x, a.y, a.width, a.height, true);
  r.fillRect(a.x + 6, a.y, 2, a.height);
  r.fillRect(a.x + (a.width - ICON) / 2 - 4, a.y + (a.height - ICON) / 2 - 4, ICON + 8, ICON + 8, false);
  r.drawIcon(BookIcon, a.x + (a.width - ICON) / 2, a.y + (a.height - ICON) / 2, ICON);
}
}  // namespace Atelier
