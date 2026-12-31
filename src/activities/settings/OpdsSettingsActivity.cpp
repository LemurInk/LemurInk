#include "OpdsSettingsActivity.h"

#include <GfxRenderer.h>
#include <HttpHeader.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
// Editable fields: Name, URL, Username, Password, Custom Header 1, Custom
// Header 2. Existing servers also show a Delete option (BASE_ITEMS + 1).
constexpr int BASE_ITEMS = 6;
constexpr int CUSTOM_HEADER_1_INDEX = 4;
constexpr int CUSTOM_HEADER_2_INDEX = 5;
}  // namespace

OpdsSettingsActivity::OpdsSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const int serverIndex)
    : UiListActivity("OpdsSettings", renderer, mappedInput), serverIndex(serverIndex) {
  // Field labels never change (unlike the values, which track editServer's fields
  // live), so they're set once here rather than every buildScreen() call.
  static constexpr StrId fieldNames[BASE_ITEMS] = {StrId::STR_SERVER_NAME,     StrId::STR_OPDS_SERVER_URL,
                                                   StrId::STR_USERNAME,        StrId::STR_PASSWORD,
                                                   StrId::STR_CUSTOM_HEADER_1, StrId::STR_CUSTOM_HEADER_2};
  for (int i = 0; i < BASE_ITEMS; i++) {
    fieldRowItems[i].label = I18N.get(fieldNames[i]);
    fieldRowItems[i].actionValue = static_cast<int16_t>(i);
  }
  fieldRowItems[BASE_ITEMS].label = tr(STR_DELETE_SERVER);
  fieldRowItems[BASE_ITEMS].actionValue = static_cast<int16_t>(BASE_ITEMS);
}

int OpdsSettingsActivity::getMenuItemCount() const {
  return BASE_ITEMS + (canDelete() ? 1 : 0) + (SETTINGS.uiTheme == CrossPointSettings::LYRA ? 1 : 0);
}

void OpdsSettingsActivity::onEnter() {
  UiListActivity::onEnter();

  isNewServer = (serverIndex < 0);
  error = Error::None;

  if (!isNewServer) {
    // Edit flow: copy the selected server into local editable state.
    // Changes are persisted field-by-field through saveServer().
    const auto* server = OPDS_STORE.getServer(static_cast<size_t>(serverIndex));
    if (server) {
      editServer = *server;
    } else {
      // Server was deleted between navigation and entering this screen — treat as new
      isNewServer = true;
      serverIndex = -1;
    }
  }
}

void OpdsSettingsActivity::activateIndex(const int index) {
  nav.selected = index;
  // Activation opens a keyboard or leaves the screen; a lingering flash would
  // gray an unrelated row.
  app.clearTapFlash();
  handleSelection();
}

bool OpdsSettingsActivity::saveServer() {
  bool success = false;

  if (isNewServer) {
    // Clearing the last field after a failed first save must also cancel Retry.
    if (editServer.name.empty() && editServer.url.empty() && editServer.username.empty() &&
        editServer.password.empty() &&
        std::none_of(editServer.customHeaders.begin(), editServer.customHeaders.end(),
                     [](const HttpHeader& header) { return !header.name.empty(); })) {
      error = Error::None;
      return false;
    }
    success = OPDS_STORE.addServer(editServer);
    if (success) {
      // After the first successful save, promote to an existing server so
      // subsequent field edits update in-place rather than creating duplicates.
      isNewServer = false;
      serverIndex = static_cast<int>(OPDS_STORE.getCount()) - 1;
    } else {
      LOG_ERR("OPS", "Failed to add OPDS server");
    }
  } else {
    // Edit flow: update the same server entry in-place.
    success = OPDS_STORE.updateServer(static_cast<size_t>(serverIndex), editServer);
    if (!success) {
      LOG_ERR("OPS", "Failed to update OPDS server at index %d", serverIndex);
    }
  }

  error = success ? Error::None : Error::Save;
  if (!success) {
    requestUpdate();
  }

  return success;
}

void OpdsSettingsActivity::handleSelection() {
  // Each field edit is saved immediately so partially configured servers
  // survive navigation and power-loss scenarios.
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA && nav.selected == getMenuItemCount() - 1) {
    if (error == Error::Save) {
      if (saveServer()) finish();
      return;
    }
    if (!isNewServer) {
      finish();
      return;
    }
    // A new catalog can be added by URL alone. Name and credentials are optional.
    nav.requestSelection(1);
  }
  if (nav.selected == 0) {
    // Server Name
    auto handler = [this](const ActivityResult& result) {
      if (!result.isCancelled) {
        const auto& kb = std::get<KeyboardResult>(result.data);
        editServer.name = kb.text;
        saveServer();
        requestUpdate();
      }
    };
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SERVER_NAME),
                                                                   editServer.name, 63, InputType::Text),
                           handler);
  } else if (nav.selected == 1) {
    // Server URL
    const std::string prefillUrl = editServer.url.empty() ? "https://" : editServer.url;
    auto handler = [this](const ActivityResult& result) {
      if (!result.isCancelled) {
        const auto& kb = std::get<KeyboardResult>(result.data);
        editServer.url = (kb.text == "https://" || kb.text == "http://") ? "" : kb.text;
        saveServer();
        requestUpdate();
      }
    };
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_OPDS_SERVER_URL),
                                                                   prefillUrl, 127, InputType::Url),
                           handler);
  } else if (nav.selected == 2) {
    // Username
    auto handler = [this](const ActivityResult& result) {
      if (!result.isCancelled) {
        const auto& kb = std::get<KeyboardResult>(result.data);
        editServer.username = kb.text;
        saveServer();
        requestUpdate();
      }
    };
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_USERNAME),
                                                                   editServer.username, 63, InputType::Text),
                           handler);
  } else if (nav.selected == 3) {
    // Password
    auto handler = [this](const ActivityResult& result) {
      if (!result.isCancelled) {
        const auto& kb = std::get<KeyboardResult>(result.data);
        editServer.password = kb.text;
        saveServer();
        requestUpdate();
      }
    };
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_PASSWORD),
                                                                   editServer.password, 63, InputType::Text),
                           handler);
  } else if (nav.selected == CUSTOM_HEADER_1_INDEX || nav.selected == CUSTOM_HEADER_2_INDEX) {
    // Custom Header 1 or 2 - single "Name: Value" line, parsed on save.
    const size_t slot = static_cast<size_t>(nav.selected == CUSTOM_HEADER_1_INDEX ? 0 : 1);
    const StrId label = nav.selected == CUSTOM_HEADER_1_INDEX ? StrId::STR_CUSTOM_HEADER_1 : StrId::STR_CUSTOM_HEADER_2;
    const std::string prefill = formatHttpHeaderLine(editServer.customHeaders[slot]);
    auto handler = [this, slot](const ActivityResult& result) {
      if (!result.isCancelled) {
        const auto& kb = std::get<KeyboardResult>(result.data);
        parseHttpHeaderLine(kb.text, editServer.customHeaders[slot]);
        saveServer();
        requestUpdate();
      }
    };
    startActivityForResult(
        std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, I18N.get(label), prefill, 160, InputType::Text),
        handler);
  } else if (nav.selected == BASE_ITEMS && canDelete()) {
    const auto& label = editServer.name.empty() ? editServer.url : editServer.name;
    auto confirm = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE_SERVER),
                                                           label.empty() ? tr(STR_UNNAMED) : label.c_str(),
                                                           tr(STR_CANCEL), tr(STR_DELETE));
    if (!confirm) return;
    startActivityForResult(std::move(confirm), [this](const ActivityResult& result) {
      if (result.isCancelled) return;
      if (!OPDS_STORE.removeServer(static_cast<size_t>(serverIndex))) {
        LOG_ERR("OPS", "Failed to remove OPDS server at index %d", serverIndex);
        error = Error::Remove;
        requestUpdate();
        return;
      }
      finish();
    });
  }
}

void OpdsSettingsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // The sub-header band touches the header, so remove the gap below it.
  auto margin = safeAreaContentMargin(renderer);
  const bool lyra = SETTINGS.uiTheme == CrossPointSettings::LYRA;
  if (!lyra) margin.top = static_cast<int16_t>(margin.top - metrics.verticalSpacing);
  screen.setContentMarginFromScreen(margin);

  // URL hint where the old sub-header band sat.
  const fui::Rect band = screen.takeTop(static_cast<int16_t>(metrics.tabBarHeight));
  const int16_t pad = screen.theme().headerSidePadding;
  if (error == Error::None) {
    screen.target().text(band.inset(fui::Insets{0, pad, 0, pad}), tr(STR_CALIBRE_URL_HINT), screen.theme().smallText);
  }
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  // fieldRowItems' labels/actionValue were set once in the constructor; only
  // the live value pointers (already pointing at editServer's own fields, no
  // new strings built) need refreshing here.
  fieldRowItems[0].value = editServer.name.empty() ? tr(STR_NOT_SET) : editServer.name.c_str();
  fieldRowItems[1].value = editServer.url.empty() ? tr(STR_NOT_SET) : editServer.url.c_str();
  fieldRowItems[2].value = editServer.username.empty() ? tr(STR_NOT_SET) : editServer.username.c_str();
  fieldRowItems[3].value = editServer.password.empty() ? tr(STR_NOT_SET) : "******";
  for (size_t i = 0; i < OpdsServer::MAX_CUSTOM_HEADERS; i++) {
    headerDisplayBuf[i] = formatHttpHeaderLine(editServer.customHeaders[i], true);
    fieldRowItems[CUSTOM_HEADER_1_INDEX + i].value =
        headerDisplayBuf[i].empty() ? tr(STR_NOT_SET) : headerDisplayBuf[i].c_str();
  }

  fui::ListProps props = makeListProps();
  props.items = fieldRowItems;
  props.count = static_cast<uint16_t>(getMenuItemCount());
  props.action = ACTION_ROW;
  props.valueInset = 8;  // air between the value and the row edge
  // Label at the value's font size: both sides of the row read as one unit.
  // maxLines=2 also marks the style caller-owned (see textStyleUnset).
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  if (lyra) {
    if (editServer.url.empty()) fieldRowItems[1].value = "https://";
    if (editServer.username.empty()) fieldRowItems[2].value = tr(STR_OPDS_OPTIONAL);
    if (editServer.password.empty()) fieldRowItems[3].value = tr(STR_OPDS_OPTIONAL);
    for (size_t i = 0; i < OpdsServer::MAX_CUSTOM_HEADERS; ++i) {
      if (headerDisplayBuf[i].empty()) fieldRowItems[CUSTOM_HEADER_1_INDEX + i].value = tr(STR_NONE_OPT);
    }
    if (canDelete()) fieldRowItems[BASE_ITEMS].label = tr(STR_DELETE);
    auto& done = fieldRowItems[props.count - 1];
    done.label = error == Error::Save ? tr(STR_RETRY) : isNewServer ? tr(STR_ADD_SERVER) : tr(STR_DONE);
    done.actionValue = static_cast<int16_t>(props.count - 1);
    styleListRows(screen, props, 68);
    if (drawFormWithActions(screen, props, canDelete() ? 2 : 1)) return;
    if (canDelete()) fieldRowItems[BASE_ITEMS].label = tr(STR_DELETE_SERVER);
  }
  syncListViewport(screen, props);
  screen.list(props);
}

const char* OpdsSettingsActivity::headerTitle() const {
  return isNewServer ? tr(STR_ADD_SERVER) : tr(STR_EDIT_OPDS_SERVER);
}

void OpdsSettingsActivity::drawFooter() {
  UiListActivity::drawFooter();
  if (error != Error::None) {
    GUI.drawPopup(renderer, tr(STR_OPDS_SAVE_FAILED));
  }
}
