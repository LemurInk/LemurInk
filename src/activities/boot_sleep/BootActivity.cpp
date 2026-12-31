#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "PocketInk.h"
#include "components/themes/lyra/LyraTheme.h"
#include "fontIds.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  if (SETTINGS.uiTheme == CrossPointSettings::LYRA) {
    Atelier::splash(renderer, Atelier::Splash::Boot, tr(STR_BOOTING));
  } else {
    pocketink::drawMark(renderer);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 70, tr(STR_POCKETINK), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 95, tr(STR_BOOTING));
  }
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - (SETTINGS.uiTheme == CrossPointSettings::LYRA ? 48 : 30),
                            CROSSPOINT_VERSION);
  renderer.displayBuffer();
}
