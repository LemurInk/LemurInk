#include "FullScreenMessageActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

void FullScreenMessageActivity::onEnter() {
  Activity::onEnter();

  const auto height = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = (renderer.getScreenHeight() - height) / 2;

  renderer.clearScreen();
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA && text == tr(STR_SD_ERROR)) {
    Atelier::splash(renderer, Atelier::Splash::NoCard, text.c_str());
  } else {
    renderer.drawCenteredText(UI_10_FONT_ID, top, text.c_str(), true, style);
  }
  renderer.displayBuffer(refreshMode);
}
