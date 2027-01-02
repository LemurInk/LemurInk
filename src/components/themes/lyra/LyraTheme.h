#pragma once

#include "components/themes/BaseTheme.h"

class GfxRenderer;

// Lyra theme metrics (zero runtime cost)
namespace LyraMetrics {
constexpr ThemeMetrics defaults = {.batteryWidth = 16,
                                   .batteryHeight = 12,
                                   // Shared anchor for every header band, including the cover-grid
                                   // home's status band; roomy enough that the strip clears the edge.
                                   .topPadding = 10,
                                   .batteryBarHeight = 20,
                                   .headerHeight = 84,
                                   .verticalSpacing = 16,
                                   .previewPadding = 12,
                                   .previewHeightPercent = 30,
                                   .contentSidePadding = 20,
                                   .listRowHeight = 40,
                                   .listRowGap = 0,
                                   .listRowRadius = 6,
                                   .listInset = 20,
                                   .listSidePadding = 8,
                                   .listSelectionStyle = 1,  // light pill
                                   .listScrollWidth = 4,
                                   .listScrollSide = 0,
                                   .listTitleBold = false,
                                   .headerSidePadding = 18,
                                   .headerUnderlineSize = 3,
                                   .headerTitleAlign = 0,  // left
                                   .menuRowHeight = 64,
                                   .menuSpacing = 8,
                                   .tabSpacing = 8,
                                   .tabBarHeight = 48,
                                   .scrollBarWidth = 4,
                                   .scrollBarRightOffset = 5,
                                   .homeTopPadding = 56,
                                   .homeCoverHeight = 226,
                                   .homeCoverTileHeight = 242,
                                   .homeRecentBooksCount = 1,
                                   .homeContinueReadingInMenu = false,
                                   .homeMenuTopOffset = 16,
                                   .buttonHintsHeight = 40,
                                   .sideButtonHintsWidth = 30,
                                   .progressBarHeight = 16,
                                   .progressBarMarginTop = 1,
                                   .statusBarHorizontalMargin = 5,
                                   .statusBarVerticalMargin = 19,
                                   .keyboardKeyHeight = 56,
                                   .keyboardKeySpacing = 0,
                                   .keyboardCenteredText = false,
                                   .keyboardVerticalOffset = -7,
                                   .keyboardTextFieldWidthPercent = 85,
                                   .popupTopOffsetRatio = 0.165f,
                                   .popupMarginX = 16,
                                   .popupMarginY = 12,
                                   .popupFrameThickness = 2,
                                   .popupCornerRadius = 6,
                                   .popupTextBold = false,
                                   .popupTextInverted = false,
                                   .popupTextBaselineOffsetY = -2,
                                   .popupProgressBarHeight = 4,
                                   .popupProgressDrawOutline = false,
                                   .popupProgressClampPercent = false,
                                   .popupProgressFillInverted = false,
                                   .popupProgressOutlineInverted = false,
                                   .optionPopupItemSpacing = 8,
                                   .optionPopupInnerPadding = 20,
                                   .optionPopupSelectionVPadding = 12,
                                   .optionPopupDialogSideMargin = 20,
                                   .textFieldHorizontalPadding = 6,
                                   .textFieldNormalThickness = 1,
                                   .textFieldCursorThickness = 3,
                                   .textFieldLineEndOffset = 0,
                                   .controlRadius = 6,
                                   .sheetRadius = 6,
                                   .capsuleRadius = 6};
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = defaults;
  v.batteryWidth = 26;
  v.batteryHeight = 15;
  v.listRowRadius = 12;
  v.listInset = 0;
  v.listSidePadding = 6;
  v.popupFrameThickness = 1;
  v.popupCornerRadius = 22;
  v.optionPopupInnerPadding = 14;
  v.optionPopupSelectionVPadding = 9;
  v.sheetRadius = 22;
  v.capsuleRadius = 22;
  return v;
}();
}  // namespace LyraMetrics

class LyraTheme : public BaseTheme {
 public:
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                  bool backButton) const override;
  void drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label,
                     const char* rightLabel = nullptr) const override;
  void drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                       const char* btn4) const override;
  void drawSideButtonHints(const GfxRenderer& renderer, const char* topBtn, const char* bottomBtn) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<std::string(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           const int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer, int progress) const override;
  void drawEmptyRecents(const GfxRenderer& renderer, const Rect rect) const;
  bool showsFileIcons() const override { return true; }
};

namespace Atelier {
int headingFont(const GfxRenderer& renderer, const char* text);
constexpr int ICON = 32;
constexpr int STATUS = 34;
constexpr int LIST_HEADER = 67;
constexpr int ROW = 72;
constexpr int DENSE_ROW = 61;
Rect content(const GfxRenderer& renderer, bool hints = false);
void status(const GfxRenderer& renderer, const char* chapter = nullptr, bool reading = false, bool hints = false);
void header(const GfxRenderer& renderer, const char* title, bool touch, const char* subtitle = nullptr,
            int height = 50);
int sectionHeader(const GfxRenderer& renderer, Rect area, const char* title, int titleWidth, bool back = false,
                  bool tail = true);
void footerDots(const GfxRenderer& renderer);
constexpr int ACTION_HEIGHT = 100;
int homeCoverHeight(const GfxRenderer& renderer);
void dim(const GfxRenderer& renderer);
Rect syncNotice(const GfxRenderer& renderer, const char* heading, const char* detail, const char* action);
void choiceButton(const GfxRenderer& renderer, Rect area, const char* label, bool filled);
void primaryButton(const GfxRenderer& renderer, Rect area, const char* label);
void wordmark(const GfxRenderer& renderer, int x, int center, int width);
void sleepingLemur(const GfxRenderer& renderer, Rect area);
// Legacy name for the shared striped-tail band.
void sectionDots(const GfxRenderer& renderer, Rect area);
enum class Splash { Boot, Sleep, NoCard };
void splash(const GfxRenderer& renderer, Splash kind, const char* message);
void action(const GfxRenderer& renderer, Rect area, UIIcon icon, const char* label, bool focused);
void progress(const GfxRenderer& renderer, Rect area, int percent, bool tailStripes = false);
int shelfTitle(const GfxRenderer& renderer, Rect line, const char* title, int font);
void cover(const GfxRenderer& renderer, Rect area, const std::string& thumbnail, const char* title = nullptr);
}  // namespace Atelier
