#include "UiListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraTheme.h"
#if FREEINK_CAP_TOUCH
#include "components/UiAppHelpers.h"
#endif
#include "fontIds.h"

namespace fui = freeink::ui;

UiListActivity::UiListActivity(const char* name, GfxRenderer& renderer, MappedInputManager& mappedInput,
                               const bool wantsTouchLongPress)
    : Activity(name, renderer, mappedInput), UiAppHost(renderer), wantsTouchLongPress(wantsTouchLongPress) {}

void UiListActivity::onEnter() {
  Activity::onEnter();
  activeNav().reset();
  keyFocus = false;
  resetUi();
  app.on(ACTION_ROW, &UiListActivity::rowActionTrampoline, this);
#if FREEINK_CAP_TOUCH
  revealedIndex.store(-1);
  app.on(ACTION_SWIPE_DELETE, &UiListActivity::swipeDeleteTrampoline, this);
#endif
  app.setScreen(&UiListActivity::screenTrampoline, this);
  requestUpdate();
}

void UiListActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<UiListActivity*>(user)->buildScreen(screen);
}

void UiListActivity::rowActionTrampoline(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<UiListActivity*>(user);
  if (event.value < 0 || event.value >= self->listCount()) return;
#if FREEINK_CAP_TOUCH
  if (self->revealedIndex.load() >= 0) {
    self->closeSwipeDelete();
    self->app.clearTapFlash();
    return;
  }
#endif
  self->keyFocus = false;
  self->onRowAction(event);
}

#if FREEINK_CAP_TOUCH
void UiListActivity::swipeDeleteTrampoline(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<UiListActivity*>(user);
  if (event.value != self->revealedIndex.load() || !self->canSwipeDelete(event.value)) return;
  self->closeSwipeDelete();
  self->app.clearTapFlash();
  self->swipeDelete(event.value);
}

void UiListActivity::closeSwipeDelete() {
  if (revealedIndex.exchange(-1) >= 0) requestUpdate();
}

void UiListActivity::configureSwipeDelete(UiScreen& screen, fui::ListProps& props) {
  const int row = revealedIndex.load();
  if (row < 0 || row >= listCount() || !canSwipeDelete(row)) return;
  swipeReveal.index = static_cast<int16_t>(row);
  swipeReveal.action = ACTION_SWIPE_DELETE;
  swipeReveal.icon = fui::bitmapFromIcon(icon_trash_2_24);
  swipeReveal.width = static_cast<int16_t>(screen.theme().rowHeight + screen.theme().spaceSm * 2);
  props.reveal = &swipeReveal;
}

bool UiListActivity::handleSwipeDeleteInput() {
  if (!mappedInput.hasTouch()) return false;
  const int openRow = revealedIndex.load();
  if (openRow >= 0) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      closeSwipeDelete();
      return true;
    }
    int x = 0;
    int y = 0;
    if (mappedInput.wasScreenTapped(x, y)) {
      fui::Interaction hit;
      bool onDelete;
      {
        RenderLock lock(*this);
        onDelete = routingReady() && app.hitPublished(x, y, ACTION_SWIPE_DELETE, hit) && hit.value == openRow;
        if (!onDelete && routingReady())
          app.route(fui::InputSnapshot{.touchReleased = true, .touchX = -1, .touchY = -1});
      }
      if (!onDelete) {
        closeSwipeDelete();
        return true;
      }
    }
  }

  int x = 0;
  int y = 0;
  const auto swipe = mappedInput.wasSwipe(&x, &y);
  if (swipe == MappedInputManager::SwipeDir::Right && openRow >= 0) {
    UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
    closeSwipeDelete();
    return true;
  }
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    closeSwipeDelete();
    return false;
  }
  if (swipe != MappedInputManager::SwipeDir::Left) return false;

  fui::Interaction hit;
  {
    RenderLock lock(*this);
    if (!routingReady() || !app.hitPublished(x, y, ACTION_ROW, hit) || !canSwipeDelete(hit.value)) return false;
  }
  UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
  revealedIndex.store(hit.value);
  requestUpdate();
  return true;
}
#endif

void UiListActivity::onRowAction(const fui::ActionEvent& event) {
  activeNav().selected = event.value;
  if (event.longPress) {
    onRowLongPress(event.value);
    return;
  }
  activateIndex(event.value);
}

bool UiListActivity::handleButtons() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onBackButton();
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    const int selected = activeNav().selected;
    if (selected >= 0 && selected < listCount()) activateIndex(selected);
    return true;
  }
  return false;
}

bool UiListActivity::routeListTouch() {
  // Touch goes through the FreeInkApp: render() registered the row hit rects;
  // route the snapshot and let the action trampoline dispatch.
  const auto route = UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
  // No pressed-state repaint: the render it triggers would drop a slow tap's
  // release inside the uiReady window (tap-to-activate needed two taps), and
  // it costs a second e-ink refresh per tap.
  if (route.routed && app.invalidated()) requestUpdate();
  return static_cast<bool>(route);  // dispatched to the action handler
}

void UiListActivity::moveSelectionTo(const int index) {
#if FREEINK_CAP_TOUCH
  closeSwipeDelete();
#endif
  keyFocus = true;
  activeNav().requestSelection(index);
  requestUpdate();
}

void UiListActivity::loop() {
  if (handleCustomInput()) return;
#if FREEINK_CAP_TOUCH
  if (handleSwipeDeleteInput()) return;
#endif
  handleListInput();
}

void UiListActivity::handleListInput() {
  if (handleButtons()) return;
  if (routeListTouch()) return;

  // Swipes scroll the viewport; the selection stays put (it may scroll
  // off-screen) and button navigation pulls the view back to it.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    auto& n = activeNav();
    const int delta = swipe == MappedInputManager::SwipeDir::Up ? n.inputPageRows() : -n.inputPageRows();
    LOG_DBG("LIST", "%s swipe delta=%d count=%d", name.c_str(), delta, listCount());
    keyFocus = false;
    n.requestScroll(delta);
    requestUpdate();
    return;
  }

  navigateButtons();
}

void UiListActivity::navigateButtons() {
  buttonNavigator.onNextPress(
      [this] { moveSelectionTo(ButtonNavigator::nextIndex(activeNav().selected, listCount())); });
  buttonNavigator.onPreviousPress(
      [this] { moveSelectionTo(ButtonNavigator::previousIndex(activeNav().selected, listCount())); });
  // Page by the rows the last build actually drew (pageRows), not the
  // fixed-height visibleRows estimate: with wrapped labels the estimate
  // overshoots and rows between pages would never be shown. The measurement
  // can be one build old while a refresh is in flight; the next layout's
  // feedback corrects the viewport.
  buttonNavigator.onNextContinuous([this] {
    const auto& n = activeNav();
    moveSelectionTo(ButtonNavigator::nextPageIndex(n.selected, listCount(), n.inputPageRows()));
  });
  buttonNavigator.onPreviousContinuous([this] {
    const auto& n = activeNav();
    moveSelectionTo(ButtonNavigator::previousPageIndex(n.selected, listCount(), n.inputPageRows()));
  });
}

void UiListActivity::syncListViewport(UiScreen& screen, fui::ListProps& props, const int selectionOffset,
                                      const bool showSelection) {
  props.toggleCheckbox = true;
  props.toggleWidth = 28;
  props.toggleHeight = 28;
  props.partialTrailingRow = true;
  const bool lyraList = SETTINGS.uiTheme == CrossPointSettings::LYRA && selectionOffset == 0;
  if (lyraList) {
    props.partialTrailingRow = false;
    props.rowGap = 0;
    if (props.rowHeight <= 0) {
      styleListRows(screen, props, props.count <= 7 ? Atelier::ROW : Atelier::DENSE_ROW);
    }
  }
  auto& n = activeNav();
  const int prevTop = n.top;
  const bool trusted = n.trusts(listCount());
  const int drawn = n.drawnRows;

  screen.syncListViewport(n, props, listCount(), selectionOffset);
  // A tap list has no implicit cursor. Keep ListNav's selected index for routing and viewport follow.
  if (lyraList && mappedInput.hasTouch() && !keyFocus && !showSelection) {
    props.rowStyles.selected = props.rowStyles.normal;
    props.rowStyles.focused = props.rowStyles.normal;
    props.rowStyles.explicitlySet = true;
  }

  // When the selection is already visible in the current viewport (based on
  // the measured drawnRows rather than the unweighted visibleRows estimate),
  // keep selection-follow anchored instead of jumping to top. Explicit swipe
  // scrolling clears followPending and must retain its new viewport.
  if (n.followPending && trusted && drawn > 0) {
    const int sel = props.selectedIndex;
    if (sel >= prevTop && sel < prevTop + drawn) {
      n.top = prevTop;
      props.topIndex = static_cast<uint16_t>(prevTop);
    }
  }
}

void UiListActivity::styleListRows(UiScreen& screen, fui::ListProps& props, const int height) {
  props.rowHeight = height;
  // A row provider prewarms glyphs for its chosen font before the draw pass.
  if (!props.rowProvider) props.labelText.font = screen.theme().bodyText.font;
  props.labelText.bold = true;
  props.valueText = screen.theme().smallText;
  props.valueText.bold = true;
  props.valueInset = 0;
  props.balanceWrappedLabelWithValue = false;
}

void UiListActivity::drawChrome() {
  const char* title = headerTitle();
  if (!title) return;
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    Atelier::header(renderer, title, mappedInput.hasTouch(), nullptr, Atelier::LIST_HEADER);
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight}, title);
}

bool UiListActivity::drawFormWithActions(UiScreen& screen, fui::ListProps& props, int actionCount) {
  if (SETTINGS.uiTheme != CrossPointSettings::LYRA || !props.items || actionCount < 1 || actionCount > 2 ||
      props.count <= actionCount)
    return false;

  constexpr int buttonHeight = 56;
  constexpr int gap = 14;
  constexpr int bottomMargin = 20;
  props = screen.resolveListProps(props);
  props.count -= actionCount;
  props.rowGap = 0;
  const auto body = screen.body();
  const int height = fui::listContentHeight(screen.target(), screen.frame().assets(), body, props);
  // Keep the entire form scrollable if wrapping or rotation leaves too little room for fixed actions.
  if (height + buttonHeight + gap + bottomMargin > body.height) {
    props.count += actionCount;
    return false;
  }
  props.scrollIndicator = false;

  const bool focus = !mappedInput.hasTouch() || keyFocus;
  const int selected = nav.selected;
  props.selectedIndex = focus && selected < props.count ? selected : -1;
  screen.list(props, height);
  const auto area = Atelier::content(renderer, true);
  const int left = area.x + 2;
  const int width = area.width - 4;
  const int split = actionCount == 2 ? width / 3 + gap : 0;
  for (int i = 0; i < actionCount; ++i) {
    const bool primary = i == actionCount - 1;
    const auto& item = props.items[props.count + i];
    const Rect r{left + (primary ? split : 0), body.bottom() - buttonHeight - bottomMargin,
                 primary ? width - split : split - gap, buttonHeight};
    Atelier::choiceButton(renderer, r, item.label, primary);
    if (focus && selected == item.actionValue)
      renderer.drawRoundedRect(r.x - 4, r.y - 4, r.width + 8, r.height + 8, 2, r.height / 2 + 4, true);
    screen.frame().hit({int16_t(r.x), int16_t(r.y), int16_t(r.width), int16_t(r.height)}, ACTION_ROW, item.actionValue,
                       fui::InputTouch);
  }
  return true;
}

void UiListActivity::drawFooter() {
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void UiListActivity::render(RenderLock&&) {
  renderer.clearScreen();
  drawChrome();
  renderUi();
  // Wrapped labels grow rows, so fewer rows can fit than the fixed-height
  // estimate ListNav plans with. list() reports the real layout back
  // (ListNav::onListRendered); when the selection landed past the drawn rows
  // the nav advanced the viewport and asked for another build. Bounded: top
  // strictly advances toward the selection each pass.
  for (int pass = 0; activeNav().consumeRebuildNeeded() && pass < 8; ++pass) {
    renderer.clearScreen();
    drawChrome();
    renderUi();
  }
  drawFooter();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

fui::Insets UiListActivity::sectionMargin(const char* title) {
  auto margin = safeAreaContentMargin(renderer);
  const auto area = Atelier::content(renderer, true);
  margin.top = Atelier::sectionHeader(renderer, area, title, area.width, true) + 12;
  return margin;
}
