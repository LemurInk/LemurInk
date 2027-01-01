---
name: Lemur.ink
description: Quiet editorial UI for FreeInk E-Ink readers
colors:
  ink: "#000000"
  paper: "#FFFFFF"
  tail-dark: "#737373"
  tail-light: "#D6D6D6"
typography:
  display:
    fontFamily: "Noto Serif"
    fontWeight: 700
  body:
    fontFamily: "Noto Serif"
    fontWeight: 400
  label:
    fontFamily: "Noto Serif"
    fontWeight: 700
rounded:
  cover: "3px"
  selection: "9px"
  card: "12px"
  pill: "22px"
spacing:
  row-gap: "8px"
  card-padding: "16px"
  content-inset: "28px"
  sleep-inset: "40px"
components:
  button-primary:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.paper}"
    rounded: "{rounded.pill}"
    height: "56px"
  tab-active:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.paper}"
    rounded: "{rounded.pill}"
    height: "44px"
  book-card:
    backgroundColor: "{colors.paper}"
    textColor: "{colors.ink}"
    rounded: "{rounded.card}"
    padding: "{spacing.card-padding}"
---

# Design System: Lemur.ink

## Overview

**Creative North Star: "The quiet reading companion"**
The interface uses an editorial monochrome hierarchy with one recognizable gesture: the Lemur's thin striped tail. Real books, dates, progress, and device information lead every screen. Decoration stays outside reading and control areas.

**Key Characteristics:**
- Monochrome E-Ink output with dithered gray bands.
- Noto Serif headings, labels, and body copy.
- Simple title-only placeholder covers.
- Supplied Lemur marks and static bitmap assets.

## Colors

Black ink on a white panel is the interface. Gray is reserved for progress tracks, selection, placeholder rules, and the striped tail.

### Primary
- **Ink** (#000000): text, icons, borders, active tabs, and primary buttons.
- **Tail dark** (#737373): dark tail bands, rendered through the panel's gray or dither path.

### Neutral
- **Paper** (#FFFFFF): screen and card background.
- **Tail light** (#D6D6D6): the tail's light bands and subtle supporting marks.

## Typography

Noto Serif provides display, body, and label roles. Existing firmware font IDs and fallbacks remain authoritative for size, glyph coverage, and line breaking.

### Hierarchy
- **Display:** bold section titles, book titles, and the large sleep-screen day.
- **Body:** regular metadata, dates, authors, and empty-state explanations.
- **Label:** bold controls, tabs, and firmware values.
- **Caption:** compact cover titles and secondary reading state.

## Layout

Use the renderer's safe area and oriented dimensions. A4 references use 28 px content insets and 40 px sleep-screen insets; other profiles derive available geometry from the same contracts. Keep status, header, content, and bottom actions in their established bands. The tail anchors to the lower-right of its allocated region and may extend to the oriented viewable right edge.

## Elevation & Depth

Surfaces are flat. Use a border for the sleep book card and dither for selection or progress; do not add shadows.

## Shapes

Cover borders use 3 px corners, list selection 9 px, the sleep card 12 px, and buttons or active tabs 22 px. The tail keeps its supplied curvature, rounded end, and alternating bands at every scale.

## Components

**Primary buttons and active tabs** invert to black with white bold text and pill corners. **Placeholder covers** contain only the book title, a short light rule, and a thin border. **Real covers** render from the book's thumbnail without added decoration. **Firmware** pairs the horizontal Lemur.ink mark with a small tail above the device rows. **Sleep** places the date beside the sleeping Lemur, a real book card below, and the wake instruction at the bottom.

## Do's and Don'ts

### Do:
- **Do** draw titles, dates, versions, authors, and progress from device data.
- **Do** preserve real covers, input ownership, safe areas, and all sleep modes.
- **Do** scale static brand bitmaps without render-loop allocation.
- **Do** check A4, X4, empty states, long titles, and text collisions.

### Don't:
- **Don't** reintroduce Atelier dot fields or decorated placeholder covers.
- **Don't** place a tail over labels, icons, tabs, buttons, or book metadata.
- **Don't** add color, shadows, or new brand artwork to these screens.
