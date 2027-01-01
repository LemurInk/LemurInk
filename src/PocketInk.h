#pragma once

#include <GfxRenderer.h>

#include <algorithm>

#define POCKETINK_NAME "Lemur.ink"

namespace pocketink {
inline void drawMark(const GfxRenderer& renderer) {
  const int left = renderer.getScreenWidth() / 2 - 54;
  const int top = renderer.getScreenHeight() / 2 - 48;
  for (int i = 0; i < 50; ++i) {
    const int inset = i * i / 125;
    renderer.fillRect(left + i, top + inset, 1, 80);
    renderer.fillRect(left + 107 - i, top + inset, 1, 80);
  }
  for (int i = 0; i < 16; ++i) {
    renderer.fillRect(left + 80 + i, top, 1, 39 - std::min(i, 15 - i), false);
  }
}
}  // namespace pocketink
