#pragma once

#include <algorithm>

#include "components/UiAppHost.h"

namespace Atelier {
constexpr int THUMB_RADIUS = 11;
constexpr int SLIDER_INSET = 56;

inline void sliderTrack(freeink::ui::DrawTarget& target, freeink::ui::Rect band, int level, int last) {
  namespace fui = freeink::ui;
  const auto black = fui::Paint::solid(fui::Color::Black);
  const int start = band.x;
  const int width = band.width;
  const int y = band.y + band.height / 2 - 2;
  target.fill(fui::makeRect(start, y - 4, width, 8), fui::Paint::dither(fui::Color::LightGray), 4);
  if (last < 1 || width < 2) return;
  const int offset = (width - 1) * std::clamp(level, 0, last) / last;
  target.fill(fui::makeRect(start, y - 4, offset, 8), black, 4);
  const int diameter = 2 * THUMB_RADIUS;
  const auto thumb = fui::makeRect(start + offset - THUMB_RADIUS, y - THUMB_RADIUS, diameter, diameter);
  target.fill(thumb, fui::Paint::solid(fui::Color::White), THUMB_RADIUS);
  target.stroke(thumb, black, 2, THUMB_RADIUS);
}

inline void slider(UiAppHost::UiScreen& screen, freeink::ui::Rect band, int level, int last,
                   freeink::ui::ActionId action) {
  namespace fui = freeink::ui;
  const auto track = band.inset(fui::Insets{0, SLIDER_INSET, 0, SLIDER_INSET});
  sliderTrack(screen.target(), track, level, last);
  if (last < 1 || track.width < 2) return;
  screen.frame().hit(fui::makeRect(track.x - THUMB_RADIUS, band.y, track.width + 2 * THUMB_RADIUS, band.height), action,
                     track.width, fui::InputTouch | fui::InputDrag);
}

inline int sliderPosition(const freeink::ui::ActionEvent& event, int last) {
  // The hit area includes both end caps. Map the thumb center onto the visible track.
  const int span = event.value - 1;
  const int x = (event.dragPermille * (span + 2 * THUMB_RADIUS) + 500) / 1000 - THUMB_RADIUS;
  return (std::clamp(x, 0, span) * last + span / 2) / span;
}
}  // namespace Atelier
