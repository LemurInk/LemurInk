#include "TextSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "ReaderFontSizes.h"
#include "ReaderLineSpacing.h"
#include "SdCardFontSystem.h"
#include "SettingLabels.h"
#include "SettingsList.h"
#include "TextSettingsPreview.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraSlider.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
// Tab labels for Font | Size | Layout | Style.
constexpr StrId TAB_NAME_IDS[] = {StrId::STR_FONT, StrId::STR_SIZE, StrId::STR_LAYOUT, StrId::STR_STYLE,
                                  StrId::STR_TEXT_OVERVIEW};

constexpr uint8_t MARGIN_PRESETS[] = {CrossPointSettings::SCREEN_MARGIN_MIN, 20, CrossPointSettings::SCREEN_MARGIN_MAX};

constexpr StrId OVERVIEW_IDS[] = {StrId::STR_FONT,          StrId::STR_SIZE,        StrId::STR_LINE_SPACING,
                                  StrId::STR_SCREEN_MARGIN, StrId::STR_TEXT_WEIGHT, StrId::STR_IMAGES};
constexpr StrId WEIGHT_IDS[] = {StrId::STR_WEIGHT_REGULAR, StrId::STR_WEIGHT_MEDIUM, StrId::STR_WEIGHT_HEAVY};
constexpr StrId LAYOUT_ROW_NAME_IDS[] = {
    StrId::STR_LINE_SPACING,          StrId::STR_WORD_SPACING,   StrId::STR_CHARACTER_SPACING, StrId::STR_EXTRA_SPACING,
    StrId::STR_PARAGRAPH_INDENTATION, StrId::STR_PARA_ALIGNMENT, StrId::STR_SCREEN_MARGIN,     StrId::STR_TEXT_WEIGHT};
constexpr StrId STYLE_ROW_NAME_IDS[] = {StrId::STR_FOCUS_READING,          StrId::STR_READING_GUIDELINES,
                                        StrId::STR_HYPHENATION_NO_PREVIEW, StrId::STR_EMBEDDED_STYLE_NO_PREVIEW,
                                        StrId::STR_TEXT_AA_NO_PREVIEW,
#if CROSSPOINT_VECTOR_FONTS
                                        StrId::STR_PUBLISHER_FONTS
#endif
};
#if CROSSPOINT_VECTOR_FONTS
constexpr StrId PUBLISHER_FONTS_IDS[] = {StrId::STR_STATE_OFF, StrId::STR_PUBLISHER_FONTS_ACCENTS,
                                         StrId::STR_PUBLISHER_FONTS_ALL};
#endif

int findCurrentFontIndex(const SdCardFontRegistry* registry, const char* sdFontFamilyName, uint8_t fontFamily) {
  if (sdFontFamilyName[0] != '\0' && registry) {
    const auto& families = registry->getFamilies();
    const auto family = std::find_if(families.begin(), families.end(), [sdFontFamilyName](const auto& candidate) {
      return candidate.name == sdFontFamilyName;
    });
    if (family != families.end()) {
      return CrossPointSettings::BUILTIN_FONT_COUNT + static_cast<int>(family - families.begin());
    }
  }

  return fontFamily < CrossPointSettings::BUILTIN_FONT_COUNT ? fontFamily : 0;
}

constexpr StrId WORD_SPACING_IDS[] = {StrId::STR_SPACING_50_PERCENT,  StrId::STR_SPACING_75_PERCENT,
                                      StrId::STR_SPACING_100_PERCENT, StrId::STR_SPACING_125_PERCENT,
                                      StrId::STR_SPACING_150_PERCENT, StrId::STR_SPACING_175_PERCENT,
                                      StrId::STR_SPACING_200_PERCENT};
constexpr int MARGIN_MIN = CrossPointSettings::SCREEN_MARGIN_MIN;
constexpr int MARGIN_MAX = CrossPointSettings::SCREEN_MARGIN_MAX;
constexpr int MARGIN_STEP = CrossPointSettings::SCREEN_MARGIN_STEP;
constexpr int WORD_SPACING_MIN = CrossPointSettings::WORD_SPACING_MIN;
constexpr int WORD_SPACING_MAX = CrossPointSettings::WORD_SPACING_MAX;
constexpr int WORD_SPACING_STEP = CrossPointSettings::WORD_SPACING_STEP;
static_assert(std::size(WORD_SPACING_IDS) == (WORD_SPACING_MAX - WORD_SPACING_MIN) / WORD_SPACING_STEP + 1);
}  // namespace

TextSettingsActivity::TextSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SdCardFontRegistry* registry, std::string sample,
                                           const char* bookTitle, const char* bookAuthor)
    : UiTabListActivity("TextSettings", renderer, mappedInput),
      bookTitle_(bookTitle),
      bookAuthor_(bookAuthor),
      registry_(registry),
      tab_(SETTINGS.uiTheme == CrossPointSettings::LYRA ? Tab::Overview : Tab::Family) {
  previewLayout_.sample = std::move(sample);
}

const char* TextSettingsActivity::tabLabel(const int index) const { return I18N.get(TAB_NAME_IDS[index]); }

void TextSettingsActivity::onEnter() {
  UiTabListActivity::onEnter();

  metrics_ = UITheme::getInstance().getMetrics();
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int safeBottom = safeArea.y + safeArea.height;
  afterHeader = safeArea.y + metrics_.topPadding + metrics_.headerHeight + metrics_.verticalSpacing;
  const int usableHeight = safeBottom - afterHeader - metrics_.verticalSpacing;
  previewHeight = usableHeight * metrics_.previewHeightPercent / 100;

  fonts_.clear();
  fonts_.reserve(CrossPointSettings::BUILTIN_FONT_COUNT + (registry_ ? registry_->getFamilyCount() : 0));
  fonts_.push_back({I18N.get(StrId::STR_NOTO_SANS), true, static_cast<uint8_t>(CrossPointSettings::NOTOSANS)});
  if (registry_) {
    const auto& families = registry_->getFamilies();
    for (int i = 0; i < static_cast<int>(families.size()); i++) {
      fonts_.push_back({families[i].name, false, static_cast<uint8_t>(CrossPointSettings::BUILTIN_FONT_COUNT + i)});
    }
  }

  rebuildSizeList();

  currentFamilyIndex_ = findCurrentFontIndex(registry_, SETTINGS.sdFontFamilyName, SETTINGS.fontFamily);
  // Per-tab ring positions (0 = tab bar, 1..N = row). The base reset each
  // tab's nav with followOnBuild armed, so each tab's first build shows its
  // remembered selection (Family/Size open on the current item).
  for (auto& n : tabNavs) n.selected = 1;  // default to the first list row
  tabNavs[static_cast<int>(Tab::Family)].selected = currentFamilyIndex_ + 1;
  tabNavs[static_cast<int>(Tab::Size)].selected = currentSizeIndex_ + 1;
  tabNavs[static_cast<int>(tab_)].selected = 0;  // screen opens with the tab bar focused, not a list row

  rebuildRowItems();
}

// Rebuilds rowItems_ (label + actionValue) for the active tab. Structural —
// call only when tab_ or its backing data (fonts_/sizes_) changes, never from
// buildScreen(), which just refreshes rowValues_/rowItems_[].value in place.
void TextSettingsActivity::rebuildRowItems() {
  if (tab_ == Tab::Overview) return;
  const int count = listCount();
  rowValues_.assign(count, std::string());
  rowItems_.clear();
  rowItems_.reserve(count);
  for (int i = 0; i < count; i++) {
    fui::ListItem item;
    switch (tab_) {
      case Tab::Family:
        item.label = fonts_[i].name.c_str();
        break;
      case Tab::Size:
        item.label = sizes_[i].name.c_str();
        break;
      case Tab::Layout:
        item.label = I18N.get(LAYOUT_ROW_NAME_IDS[i]);
        break;
      case Tab::Style:
        item.label = I18N.get(STYLE_ROW_NAME_IDS[i]);
        break;
      default:
        break;
    }
    item.actionValue = static_cast<int16_t>(i);
    rowItems_.push_back(item);
  }
}

// The selectable sizes belong to the active family, so this runs on entry and
// again after every family change. A family change goes through ensureLoaded(),
// which snaps SETTINGS.fontPointSize into the new family's set — but entry does
// not, so the highlight is resolved by snapping rather than by exact match.
void TextSettingsActivity::rebuildSizeList() {
  const std::vector<uint8_t> points = readerFontPointSizes(registry_, SETTINGS.sdFontFamilyName);

  // The stored size can still sit outside this family's set — e.g. the family
  // was deleted while selected, or the card was swapped. Highlight the size the
  // reader actually renders, which getReaderFontId() resolves the same way.
  const uint8_t selectedPt = snapToNearestPointSize(points, SETTINGS.fontPointSize);

  sizes_.clear();
  sizes_.reserve(points.size());
  currentSizeIndex_ = 0;
  for (const uint8_t pt : points) {
    // "pt" is deliberately not translated: it is the typographic unit symbol,
    // written the same way in every language CrossPoint ships.
    char label[12];
    snprintf(label, sizeof(label), "%u pt", pt);
    if (pt == selectedPt) currentSizeIndex_ = static_cast<int>(sizes_.size());
    sizes_.push_back({label, pt});
  }
}

void TextSettingsActivity::onTabAction(const int index) {
  if (optionPopup_.isActive()) return;
  if (tab_ != static_cast<Tab>(index)) {
    RenderLock lock;
    closeRouting();
    tab_ = static_cast<Tab>(index);
    rebuildRowItems();
    auto& n = activeNav();
    n.selected = 0;          // tab taps land with the tab bar focused (legacy tap behavior)
    n.followOnBuild = true;  // pull the new tab's viewport to its remembered selection
    requestUpdate();
  }
  // The switched-to tab repaints as the selected pill; a flash overlay on top
  // of it just repaints the pill in the focused style.
  app.clearTapFlash();
}

void TextSettingsActivity::activateIndex(const int index) {
  if (optionPopup_.isActive()) return;
  // Most rows repaint a different surface (popup, preview, new value);
  // a lingering tap flash would gray an unrelated element.
  app.clearTapFlash();
  if (tab_ == Tab::Overview) activeNav().selected = 0;
  activateRow(index);
}

bool TextSettingsActivity::handleCustomInput() {
  if (optionPopup_.handleInput(mappedInput, [this] { requestUpdate(); })) return true;
  if (tab_ != Tab::Overview || !mappedInput.hasTouch()) return false;

  // A slider owns the entire contact. Commit only the release, never each held frame.
  const auto touch = routeTouch(mappedInput, false, true);
  if (!touch.routed) return false;
  if (!touch.snap.touchReleased) return true;
  if (!touch) {
    // The left end of a slider overlaps the global Back swipe zone.
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) return false;
    if (mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Down) finish();
    return true;
  }
  app.clearTapFlash();
  const auto& event = touch.event;
  if (event.action < ACTION_TAB_USER) return true;
  switch (static_cast<SheetAction>(event.action)) {
    case SheetAction::Dismiss:
      finish();
      return true;
    case SheetAction::Size: {
      const int index = Atelier::sliderPosition(event, sizes_.size() - 1);
      if (index == currentSizeIndex_) return true;
      applySize(index);
      break;
    }
    case SheetAction::Spacing: {
      const int index = Atelier::sliderPosition(event, std::size(LINE_SPACING_IDS) - 1);
      if (index == SETTINGS.lineSpacing) return true;
      SETTINGS.lineSpacing = index;
      break;
    }
    case SheetAction::Weight: {
      const int index = Atelier::sliderPosition(event, std::size(WEIGHT_IDS) - 1);
      if (index == SETTINGS.textWeight) return true;
      SETTINGS.textWeight = index;
      break;
    }
    case SheetAction::Margin:
      if (SETTINGS.screenMargin == event.value) return true;
      SETTINGS.screenMargin = event.value;
      break;
    case SheetAction::Image:
      if (SETTINGS.imageRendering == event.value) return true;
      SETTINGS.imageRendering = event.value;
      break;
  }
  SETTINGS.saveToFile();
  requestUpdate();
  return true;
}

bool TextSettingsActivity::handleButtons() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (SETTINGS.uiTheme == CrossPointSettings::LYRA && tab_ != Tab::Overview) {
      onTabAction(static_cast<int>(Tab::Overview));
    } else {
      finish();
    }
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (ringPos() == 0) {
      switchTab();
    } else {
      activateRow(ringPos() - 1);
    }
    return true;
  }

  return false;
}

void TextSettingsActivity::buildScreen(UiScreen& screen) {
  if (tab_ == Tab::Overview) {
    buildOverview(screen);
    return;
  }
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int tabTop = afterHeader + previewHeight;
  const int rightInset = renderer.getScreenWidth() - (safeArea.x + safeArea.width);
  const int bottomInset = renderer.getScreenHeight() - (safeArea.y + safeArea.height);
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(tabTop), static_cast<int16_t>(rightInset),
                                                static_cast<int16_t>(bottomInset), static_cast<int16_t>(safeArea.x)});

  buildTabBar(screen);

  // rowItems_ (label/actionValue) was built by rebuildRowItems() when the tab
  // was last switched; only the live value text needs refreshing here, by
  // assigning into the existing rowValues_ strings (no vector growth) rather
  // than building a new items/values vector on every render.
  const int count = listCount();
  for (int i = 0; i < count; i++) {
    switch (tab_) {
      case Tab::Family:
        rowValues_[i] = (i == currentFamilyIndex_) ? tr(STR_SELECTED) : "";
        break;
      case Tab::Size:
        rowValues_[i] = (i == currentSizeIndex_) ? tr(STR_SELECTED) : "";
        break;
      case Tab::Layout:
        rowValues_[i] = layoutValueText(i);
        break;
#if CROSSPOINT_VECTOR_FONTS
      case Tab::Style:
        if (i == static_cast<int>(StyleRow::PublisherFonts)) {
          const uint8_t v = SETTINGS.publisherFonts;
          rowValues_[i] = I18N.get(v < std::size(PUBLISHER_FONTS_IDS) ? PUBLISHER_FONTS_IDS[v] : StrId::STR_STATE_OFF);
        }
        break;
#endif
      default:
        break;
    }
    rowItems_[i].value = rowValues_[i].empty() ? nullptr : rowValues_[i].c_str();
    if (SETTINGS.uiTheme == CrossPointSettings::LYRA && (tab_ == Tab::Family || tab_ == Tab::Size)) {
      GUI.setCheckboxRow(rowItems_[i], !rowValues_[i].empty());
    } else if (tab_ == Tab::Style && rowValues_[i].empty()) {
      GUI.setCheckboxRow(rowItems_[i], styleRowChecked(i));
    } else if (tab_ == Tab::Layout && i == static_cast<int>(LayoutRow::ParaSpacing)) {
      GUI.setCheckboxRow(rowItems_[i], SETTINGS.extraParagraphSpacing);
    }
  }

  fui::ListProps props = makeListProps();
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowItems_.size());
  props.action = ACTION_ROW;
  props.valueInset = 8;  // air between the value and the row edge
  // Titles match the value's font size (smallText) so both sides of a row
  // read as one unit; labels that still don't fit wrap onto a second line.
  // maxLines=2 also marks the style explicitly set (see SettingsActivity).
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncTabListViewport(screen, props);
  screen.list(props);
}

const char* TextSettingsActivity::confirmLabelText() const {
  if (ringPos() == 0) {
    // Confirm on the tab bar advances to the next tab.
    return tabLabel((activeTab() + 1) % tabCount());
  }
  switch (tab_) {
    case Tab::Layout:
      return ringPos() - 1 == static_cast<int>(LayoutRow::ParaSpacing) ? tr(STR_TOGGLE) : tr(STR_SELECT);
    case Tab::Style:
#if CROSSPOINT_VECTOR_FONTS
      if (ringPos() - 1 == static_cast<int>(StyleRow::PublisherFonts)) return tr(STR_SELECT);
#endif
      return tr(STR_TOGGLE);
    default:
      return tr(STR_SELECT);
  }
}

void TextSettingsActivity::drawChrome() {
  if (tab_ == Tab::Overview) return;
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    Atelier::header(renderer, tr(STR_TEXT_SETTINGS), mappedInput.hasTouch());
  } else {
    GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false), tr(STR_TEXT_SETTINGS));
  }

  const char* familyName = (currentFamilyIndex_ >= 0 && currentFamilyIndex_ < static_cast<int>(fonts_.size()))
                               ? fonts_[currentFamilyIndex_].name.c_str()
                               : "";
  const char* sizeName = (currentSizeIndex_ >= 0 && currentSizeIndex_ < static_cast<int>(sizes_.size()))
                             ? sizes_[currentSizeIndex_].name.c_str()
                             : "";
  char labelBuf[128];
  snprintf(labelBuf, sizeof(labelBuf), "%s \"%s, %s\"", tr(STR_PREVIEW), familyName, sizeName);
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect previewBounds{safeArea.x, afterHeader, safeArea.width, previewHeight};
  const auto [savedX, savedY, savedWidth, savedHeight] = renderer.getClipRect();
  const int clipLeft = std::max(previewBounds.x, savedX);
  const int clipTop = std::max(previewBounds.y, savedY);
  const int clipRight = std::min(previewBounds.x + previewBounds.width, savedX + savedWidth);
  const int clipBottom = std::min(previewBounds.y + previewBounds.height, savedY + savedHeight);
  renderer.setClipRect(clipLeft, clipTop, std::max(0, clipRight - clipLeft), std::max(0, clipBottom - clipTop));
  textsettings::renderPreview(renderer, previewLayout_, metrics_.previewPadding, metrics_.verticalSpacing,
                              previewBounds, labelBuf);
  renderer.setClipRect(savedX, savedY, savedWidth, savedHeight);
}

void TextSettingsActivity::drawFooter() {
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirmLabelText(), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void TextSettingsActivity::render(RenderLock&& lock) {
  if (optionPopup_.processRender(renderer, mappedInput)) return;  // picker draws over everything
  UiListActivity::render(std::move(lock));
}

// Font switching runs on the main task from loop(), which deliberately holds no
// RenderLock. ensureLoaded() deletes the resident SdCardFont before loading the
// next one, and the render task walks that same object inside the preview's
// prewarmCache() — so without this lock a font switch can free the mini glyph
// arrays out from under prewarmStyle() (crash: null s.miniGlyphs mid-read/sort).
void TextSettingsActivity::applyFamily(int listIndex) {
  RenderLock lock;
  const auto& font = fonts_[listIndex];
  if (font.isBuiltin) {
    SETTINGS.fontFamily = font.settingIndex;
    SETTINGS.sdFontFamilyName[0] = '\0';
    sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
    currentFamilyIndex_ = listIndex;
  } else if (registry_) {
    if (registry_->findFamily(font.name)) {
      strncpy(SETTINGS.sdFontFamilyName, font.name.c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
      SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
      currentFamilyIndex_ = listIndex;
    }
  }

  if (currentFamilyIndex_ != listIndex) return;  // switch failed — keep the old size list

  // The new family ships its own set of point sizes, and ensureLoaded() may have
  // snapped the selection into it, so the Size tab's list and its nav position
  // both have to be rebuilt.
  rebuildSizeList();
  tabNavs[static_cast<int>(Tab::Size)].selected = currentSizeIndex_ + 1;
}

void TextSettingsActivity::activateRow(int row) {
  switch (tab_) {
    case Tab::Overview: {
      switch (OVERVIEW_IDS[row]) {
        case StrId::STR_FONT:
        case StrId::STR_SIZE: {
          const bool family = row == 0;
          std::vector<std::string> options;
          options.reserve(family ? fonts_.size() : sizes_.size());
          if (family) {
            for (const auto& font : fonts_) options.push_back(font.name);
          } else {
            for (const auto& size : sizes_) options.push_back(size.name);
          }
          optionPopup_.show(OVERVIEW_IDS[row], std::move(options), family ? currentFamilyIndex_ : currentSizeIndex_,
                            [this, family](int index) {
                              if (index < 0 || index == (family ? currentFamilyIndex_ : currentSizeIndex_)) return;
                              if (family)
                                applyFamily(index);
                              else
                                applySize(index);
                              SETTINGS.saveToFile();
                            });
          requestUpdate();
          break;
        }
        case StrId::STR_LINE_SPACING:
          confirmLayoutRow(static_cast<int>(LayoutRow::LineSpacing));
          break;
        case StrId::STR_SCREEN_MARGIN:
          confirmLayoutRow(static_cast<int>(LayoutRow::ScreenMargin));
          break;
        case StrId::STR_TEXT_WEIGHT:
          confirmLayoutRow(static_cast<int>(LayoutRow::TextWeight));
          break;
        case StrId::STR_IMAGES:
          optionPopup_.show(StrId::STR_IMAGES, IMAGE_MODE_IDS, std::size(IMAGE_MODE_IDS), SETTINGS.imageRendering,
                            [](int index) {
                              if (index < 0) return;
                              SETTINGS.imageRendering = static_cast<uint8_t>(index);
                              SETTINGS.saveToFile();
                            });
          requestUpdate();
          break;
        default:
          break;
      }
      break;
    }
    case Tab::Family:
      if (row != currentFamilyIndex_ || (fonts_[row].isBuiltin && SETTINGS.sdFontFamilyName[0] != '\0')) {
        applyFamily(row);
        // Persist immediately (like SettingsActivity's per-change saves): the
        // parent's result callback only runs on a normal finish(), so relying
        // on it loses the change when this screen is left via the home
        // gesture/key or a sleep. Saved here, not inside applyFamily, so the
        // SD write happens outside its RenderLock.
        if (currentFamilyIndex_ == row) {
          SETTINGS.saveToFile();
        }
        requestUpdate();
      }
      break;
    case Tab::Size:
      if (row != currentSizeIndex_) {
        applySize(row);
        SETTINGS.saveToFile();
        requestUpdate();
      }
      break;
    case Tab::Layout:
      confirmLayoutRow(row);
      break;
    case Tab::Style:
      confirmStyleRow(row);
      break;
    default:
      break;
  }
}

// Same RenderLock rationale as applyFamily(): a size change reloads the SD font
// file, which frees and replaces the SdCardFont the render task may be reading.
void TextSettingsActivity::applySize(int listIndex) {
  RenderLock lock;

  currentSizeIndex_ = listIndex;
  SETTINGS.fontPointSize = sizes_[listIndex].pointSize;
  sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
}

void TextSettingsActivity::confirmLayoutRow(int row) {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::ParaSpacing:
      SETTINGS.extraParagraphSpacing = !SETTINGS.extraParagraphSpacing;
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case LayoutRow::ParaIndentation: {
      optionPopup_.show(StrId::STR_PARAGRAPH_INDENTATION, paragraphIndentOptionLabels(),
                        paragraphIndentToMenuIndex(SETTINGS.paragraphIndentSpaces), [](int idx) {
                          if (idx >= 0) {
                            SETTINGS.paragraphIndentSpaces = paragraphIndentFromMenuIndex(static_cast<uint8_t>(idx));
                            SETTINGS.saveToFile();
                          }
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::LineSpacing:
      optionPopup_.show(StrId::STR_LINE_SPACING, LINE_SPACING_IDS, static_cast<int>(std::size(LINE_SPACING_IDS)),
                        SETTINGS.lineSpacing, [](int idx) {
                          SETTINGS.lineSpacing = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::Alignment:
      optionPopup_.show(StrId::STR_PARA_ALIGNMENT, ALIGNMENT_IDS, static_cast<int>(std::size(ALIGNMENT_IDS)),
                        SETTINGS.paragraphAlignment, [](int idx) {
                          SETTINGS.paragraphAlignment = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::WordSpacing: {
      const int cur = (std::clamp<int>(SETTINGS.wordSpacing, WORD_SPACING_MIN, WORD_SPACING_MAX) - WORD_SPACING_MIN) /
                      WORD_SPACING_STEP;
      optionPopup_.show(StrId::STR_WORD_SPACING, WORD_SPACING_IDS, static_cast<int>(std::size(WORD_SPACING_IDS)), cur,
                        [](int idx) {
                          SETTINGS.wordSpacing = static_cast<uint8_t>(WORD_SPACING_MIN + idx * WORD_SPACING_STEP);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::CharacterSpacing:
      optionPopup_.show(StrId::STR_CHARACTER_SPACING, CHARACTER_SPACING_IDS,
                        static_cast<int>(std::size(CHARACTER_SPACING_IDS)), SETTINGS.characterSpacing, [](int idx) {
                          SETTINGS.characterSpacing = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::TextWeight:
      optionPopup_.show(StrId::STR_TEXT_WEIGHT, WEIGHT_IDS, std::size(WEIGHT_IDS), SETTINGS.textWeight, [](int index) {
        if (index < 0 || index == SETTINGS.textWeight) return;
        SETTINGS.textWeight = index;
        SETTINGS.saveToFile();
      });
      requestUpdate();
      break;
    case LayoutRow::ScreenMargin: {
      std::vector<std::string> options;
      options.reserve((MARGIN_MAX - MARGIN_MIN) / MARGIN_STEP + 1);
      for (int m = MARGIN_MIN; m <= MARGIN_MAX; m += MARGIN_STEP) options.push_back(std::to_string(m));
      const int cur = (std::clamp<int>(SETTINGS.screenMargin, MARGIN_MIN, MARGIN_MAX) - MARGIN_MIN) / MARGIN_STEP;
      optionPopup_.show(StrId::STR_SCREEN_MARGIN, std::move(options), cur, [](int idx) {
        SETTINGS.screenMargin = static_cast<uint8_t>(MARGIN_MIN + idx * MARGIN_STEP);
        SETTINGS.saveToFile();
      });
      requestUpdate();
      break;
    }

    default:
      break;
  }
}

std::string TextSettingsActivity::layoutValueText(int row) const {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::LineSpacing: {
      const uint8_t v = SETTINGS.lineSpacing;
      return I18N.get(LINE_SPACING_IDS[v < std::size(LINE_SPACING_IDS) ? v : CrossPointSettings::LINE_SPACING_120]);
    }
    case LayoutRow::ParaIndentation: {
      if (SETTINGS.paragraphIndentSpaces == PARAGRAPH_INDENT_BOOK_STYLE) return tr(STR_BOOK_S_STYLE);
      return std::to_string(std::clamp<int>(SETTINGS.paragraphIndentSpaces, 0, 5));
    }
    case LayoutRow::Alignment: {
      const uint8_t v = SETTINGS.paragraphAlignment;
      return v < std::size(ALIGNMENT_IDS) ? I18N.get(ALIGNMENT_IDS[v]) : I18N.get(StrId::STR_JUSTIFY);
    }
    case LayoutRow::WordSpacing:
      return std::to_string(SETTINGS.wordSpacing) + "%";
    case LayoutRow::CharacterSpacing: {
      const uint8_t v = SETTINGS.characterSpacing;
      return v < std::size(CHARACTER_SPACING_IDS) ? I18N.get(CHARACTER_SPACING_IDS[v])
                                                  : I18N.get(StrId::STR_SPACING_ZERO);
    }
    case LayoutRow::TextWeight:
      return I18N.get(WEIGHT_IDS[SETTINGS.textWeight]);
    case LayoutRow::ScreenMargin:
      return std::to_string(SETTINGS.screenMargin);

    default:
      return "";
  }
}

void TextSettingsActivity::confirmStyleRow(int row) {
  switch (static_cast<StyleRow>(row)) {
    case StyleRow::FocusReading:
      SETTINGS.focusReadingEnabled = !SETTINGS.focusReadingEnabled;
      break;
    case StyleRow::ReadingGuidelines:
      SETTINGS.readingGuidelinesEnabled = !SETTINGS.readingGuidelinesEnabled;
      break;
    case StyleRow::Hyphenation:
      SETTINGS.hyphenationEnabled = !SETTINGS.hyphenationEnabled;
      break;
    case StyleRow::EmbeddedStyle:
      SETTINGS.embeddedStyle = !SETTINGS.embeddedStyle;
      break;
    case StyleRow::AntiAliasing:
      SETTINGS.textAntiAliasing = !SETTINGS.textAntiAliasing;
      break;
#if CROSSPOINT_VECTOR_FONTS
    case StyleRow::PublisherFonts:
      optionPopup_.show(StrId::STR_PUBLISHER_FONTS, PUBLISHER_FONTS_IDS,
                        static_cast<int>(std::size(PUBLISHER_FONTS_IDS)), SETTINGS.publisherFonts, [](int idx) {
                          SETTINGS.publisherFonts = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      return;
#endif

    default:
      return;
  }
  SETTINGS.saveToFile();
  requestUpdate();
}

bool TextSettingsActivity::styleRowChecked(int row) const {
  switch (static_cast<StyleRow>(row)) {
    case StyleRow::FocusReading:
      return SETTINGS.focusReadingEnabled;
    case StyleRow::ReadingGuidelines:
      return SETTINGS.readingGuidelinesEnabled;
    case StyleRow::Hyphenation:
      return SETTINGS.hyphenationEnabled;
    case StyleRow::EmbeddedStyle:
      return SETTINGS.embeddedStyle;
    case StyleRow::AntiAliasing:
      return SETTINGS.textAntiAliasing;

    default:
      return false;
  }
}

int TextSettingsActivity::tabCount() const {
  return static_cast<int>(SETTINGS.uiTheme == CrossPointSettings::LYRA ? Tab::Count : Tab::Overview);
}

void TextSettingsActivity::switchTab(const int direction) {
  RenderLock lock;
  closeRouting();
  const bool onTabBar = ringPos() == 0;
  const int count = tabCount();
  tab_ = static_cast<Tab>((static_cast<int>(tab_) + direction + count) % count);
  rebuildRowItems();
  auto& n = activeNav();
  if (onTabBar) n.selected = 0;
  n.followOnBuild = true;  // pull the new tab's viewport to its remembered selection
  requestUpdate();
}

int TextSettingsActivity::listCount() const {
  switch (tab_) {
    case Tab::Overview:
      return std::size(OVERVIEW_IDS);
    case Tab::Family:
      return static_cast<int>(fonts_.size());
    case Tab::Size:
      return static_cast<int>(sizes_.size());
    case Tab::Layout:
      return static_cast<int>(LayoutRow::Count);
    case Tab::Style:
      return static_cast<int>(StyleRow::Count);

    default:
      return 0;
  }
}

void TextSettingsActivity::buildOverview(UiScreen& screen) {
  HeaderBackTapTarget::clear();
  Atelier::status(renderer, nullptr, false, true);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int height = safe.height * (safe.width > safe.height ? 78 : 64) / 100;
  const auto box = fui::makeRect(safe.x + 2, safe.y + safe.height - height, safe.width - 4, height - 2);
  const int pad = metrics_.contentSidePadding;
  int top = safe.y + Atelier::STATUS + metrics_.previewPadding;
  const char* title = bookTitle_ && *bookTitle_ ? bookTitle_ : tr(STR_TEXT_SETTINGS);
  const int font = Atelier::headingFont(renderer, title);
  const int titleH = renderer.getLineHeight(font);
  if (bookAuthor_ && *bookAuthor_ && box.y - top >= titleH + 110) {
    renderer.drawText(SMALL_FONT_ID, safe.x + pad, top,
                      renderer.truncatedText(SMALL_FONT_ID, bookAuthor_, safe.width - 2 * pad).c_str());
    top += renderer.getLineHeight(SMALL_FONT_ID);
  }
  if (box.y - top >= titleH + 78) {
    renderer.drawText(font, safe.x + pad, top, renderer.truncatedText(font, title, safe.width - 2 * pad).c_str());
    top += titleH + 6;
    renderer.fillRect(safe.x + pad, top, 32, 3, true);
    top += 6;
  }
  const auto [savedX, savedY, savedWidth, savedHeight] = renderer.getClipRect();
  if (box.y - top > 88) Atelier::sectionWaves(renderer, Rect{safe.x + safe.width / 2, box.y - 85, safe.width / 2, 85});
  renderer.setClipRect(safe.x, top, safe.width, box.y - top);
  textsettings::renderPreview(renderer, previewLayout_, metrics_.previewPadding, 0,
                              Rect{safe.x, top, safe.width, box.y - top}, nullptr);
  renderer.setClipRect(savedX, savedY, savedWidth, savedHeight);

  auto& target = screen.target();
  const auto black = fui::Paint::solid(fui::Color::Black);
  const auto gray = fui::Paint::dither(fui::Color::LightGray);
  fui::SheetProps sheet;
  sheet.anchor = fui::SheetEdge::Bottom;
  sheet.ruleWidth = 0;
  sheet.grabberWidth = 72;
  sheet.grabberInset = 12;
  sheet.grabber = fui::Paint::dither(fui::Color::DarkGray);
  sheet.radius = 22;
  sheet.dismissAction = static_cast<fui::ActionId>(SheetAction::Dismiss);
  fui::sheet(screen.frame(), box, sheet);
  target.stroke(box, fui::Paint::dither(fui::Color::DarkGray), 1, sheet.radius);
  const auto body = fui::sheetContentRect(box, sheet).inset(fui::Insets{0, 22, 8, 22});
  const int x = body.x, w = body.width;
  const int rowH = body.height / listCount();
  const int mid = x + w / 2;
  const auto row = [&](int index) {
    const auto band = fui::makeRect(x, body.y + rowH * index, w, rowH);
    if (index) target.fill(fui::makeRect(x, band.y, w, 1), fui::Paint::dither(fui::Color::DarkGray));
    if (ringPos() == index + 1) target.stroke(fui::makeRect(x - 10, band.y + 2, w + 20, rowH - 4), black, 2, 10);
    return band;
  };
  auto label = screen.theme().bodyText;
  if (rowH < 68) label = screen.theme().smallText;
  label.bold = true;
  auto right = label;
  right.align = fui::TextAlign::Right;
  auto center = label;
  center.align = fui::TextAlign::Center;
  const auto hit = [&](fui::Rect rect, SheetAction action, int value) {
    screen.frame().hit(rect, static_cast<fui::ActionId>(action), value, fui::InputTouch);
  };
  const auto first = row(0);
  const int cy = first.y + rowH / 2;
  const auto badge = fui::makeRect(x, cy - 23, 46, 46);
  target.fill(badge, gray, 10);
  if (!mappedInput.hasTouch() && ringPos() == 0) target.stroke(badge, black, 2, 10);
  target.text(badge, tr(STR_TEXT_OVERVIEW), center);
  screen.frame().hit(fui::makeRect(x, first.y, 54, rowH), ACTION_TAB, static_cast<int>(Tab::Family), fui::InputTouch);
  target.text(fui::makeRect(x + 62, first.y, w / 2 - 68, rowH), tr(STR_FONT), label);
  target.text(fui::makeRect(mid, first.y, w / 2 - 30, rowH), fonts_[currentFamilyIndex_].name.c_str(), right);
  renderer.drawLine(body.right() - 17, cy - 8, body.right() - 9, cy, 3, true);
  renderer.drawLine(body.right() - 9, cy, body.right() - 17, cy + 8, 3, true);
  screen.frame().hit(fui::makeRect(x + 54, first.y, w - 54, rowH), ACTION_ROW, 0, fui::InputTouch);

  const auto slider = [&](int index, const char* name, const char* value, int level, int last, SheetAction action) {
    const auto band = row(index);
    const int half = std::min(rowH / 2, std::max(28, rowH - 44));
    target.text(fui::makeRect(x, band.y + 2, w - 90, half), name, label);
    target.text(fui::makeRect(body.right() - 90, band.y + 2, 90, half), value, right);
    screen.frame().hit(fui::makeRect(x, band.y, w, half), ACTION_ROW, index, fui::InputTouch);
    const int y = band.y + half + (rowH - half) / 2 - 2;
    if (action != SheetAction::Spacing) {
      auto small = screen.theme().smallText;
      small.align = fui::TextAlign::Center;
      target.text(fui::makeRect(x, y - 16, 36, 32), tr(STR_TEXT_SCALE_LETTER), small);
      target.text(fui::makeRect(body.right() - 36, y - 16, 36, 32), tr(STR_TEXT_SCALE_LETTER), center);
    } else {
      for (int i = -1; i <= 1; ++i) {
        for (int side : {0, 1}) {
          const int left = side ? body.right() - 32 : x + 4;
          const int line = y + i * (side ? 11 : 7);
          renderer.fillRect(left, line, 4, 2, true);
          renderer.fillRect(left + 8, line, 20, 2, true);
        }
      }
    }
    Atelier::slider(screen, fui::makeRect(x, band.y + half, w, rowH - half), level, last,
                    static_cast<fui::ActionId>(action));
  };
  slider(1, tr(STR_TEXT_SIZE), sizes_[currentSizeIndex_].name.c_str(), currentSizeIndex_, sizes_.size() - 1,
         SheetAction::Size);
  char spacing[16];
  const int percent = static_cast<int>(SETTINGS.getReaderLineCompression() * 100 + 0.5f);
  const int fraction = percent % 100;
  snprintf(spacing, sizeof(spacing), tr(STR_TEXT_MULTIPLIER), percent / 100, fraction % 10 ? fraction : fraction / 10);
  slider(2, tr(STR_TEXT_SPACING), spacing, SETTINGS.lineSpacing, std::size(LINE_SPACING_IDS) - 1, SheetAction::Spacing);

  const int split = x + w * 41 / 100;
  const int pillH = std::min(52, rowH - 10);
  const auto choices = [&](int index, const char* name, const char* detail) {
    const auto band = row(index);
    const auto titleRect = fui::makeRect(x, band.y, split - x - 8, rowH);
    screen.frame().hit(titleRect, ACTION_ROW, index, fui::InputTouch);
    auto titleBand = titleRect;
    if (detail) {
      titleBand.height /= 2;
      target.text(fui::makeRect(x, band.y + rowH / 2, titleBand.width, rowH / 2), detail, screen.theme().smallText);
    }
    target.text(titleBand, name, label);
    const auto pill = fui::makeRect(split, band.y + (rowH - pillH) / 2, body.right() - split, pillH);
    target.fill(pill, gray, pillH / 2);
    return pill;
  };
  char margin[12];
  snprintf(margin, sizeof(margin), tr(STR_TEXT_PIXELS), SETTINGS.screenMargin);
  const auto margins = choices(3, tr(STR_TEXT_MARGINS), margin);
  for (int i = 0; i < static_cast<int>(std::size(MARGIN_PRESETS)); ++i) {
    const int width = margins.width / std::size(MARGIN_PRESETS);
    const auto slot = fui::makeRect(split + i * width, margins.y, width, pillH);
    const bool active = SETTINGS.screenMargin == MARGIN_PRESETS[i];
    if (active) target.fill(slot, black, pillH / 2);
    const int left = slot.x + width / 2 - 13, y = slot.y + pillH / 2 - 14;
    renderer.drawRoundedRect(left, y, 26, 28, 2, 4, !active);
    renderer.drawRoundedRect(left + 4 + 2 * i, y + 4, 18 - 4 * i, 20, 1, 2, !active);
    hit(slot, SheetAction::Margin, MARGIN_PRESETS[i]);
  }
  slider(4, tr(STR_TEXT_WEIGHT), "", SETTINGS.textWeight, std::size(WEIGHT_IDS) - 1, SheetAction::Weight);
  const int mode = SETTINGS.imageRendering;
  const bool simple = mode == CrossPointSettings::IMAGES_DISPLAY || mode == CrossPointSettings::IMAGES_SUPPRESS;
  const auto images =
      choices(5, tr(STR_TEXT_IMAGES),
              simple || mode >= int(std::size(IMAGE_MODE_IDS)) ? nullptr : I18N.get(IMAGE_MODE_IDS[mode]));
  for (int i = 0; i < 2; ++i) {
    const int value = i ? CrossPointSettings::IMAGES_SUPPRESS : CrossPointSettings::IMAGES_DISPLAY;
    const auto slot = fui::makeRect(split + i * (images.width / 2), images.y, images.width / 2, pillH);
    center.inverted = mode == value;
    if (center.inverted) target.fill(slot, black, pillH / 2);
    target.text(slot, i ? tr(STR_HIDE) : tr(STR_TEXT_SHOW), center);
    hit(slot, SheetAction::Image, value);
  }
}
