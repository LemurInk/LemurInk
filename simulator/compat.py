"""Supply the physical-pixel scale for the six pinned, non-Plus SDL profiles."""
from pathlib import Path

Import("env")

header = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV/simulator/src/HalDisplay.h"))
source = header.read_text()
anchor = "  using Controller = BoardConfig::DisplayController;"
if "static constexpr float UI_SCALE" not in source:
    if source.count(anchor) != 1:
        raise RuntimeError("Review simulator HAL compatibility before building")
    header.write_text(source.replace(anchor, anchor + "\n  static constexpr float UI_SCALE = 1.0f;"))

# No physical panel to measure. Report failure and never save a VCOM value.
source = header.read_text()
if "calibrateVcom(" not in source:
    header.write_text(source.replace(anchor, anchor + "\n  uint8_t calibrateVcom() { return 0; }"))

# SDL has no retained physical glass. The dummy video driver needs software rendering.
source = header.read_text()
if "setGlassFrame(" not in source:
    header.write_text(source.replace(anchor, anchor + "\n  void setGlassFrame(const uint8_t*) {}"))
display = header.with_suffix(".cpp")
source = display.read_text()
old = "SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED)"
if old in source:
    display.write_text(source.replace(old, "SDL_CreateRenderer(window, -1, 0)"))

# A zero-timestamp capture follows every display, so the last pre-sleep frame is
# deterministic. The existing after-wake promotion clears the schedule on reboot.
old = "    event.handled = true;\n    saveRendererBmp(event.path);"
new = "    if (event.atMs != 0) event.handled = true;\n    saveRendererBmp(event.path);"
if old in source:
    display.write_text(source.replace(old, new))

# The X3 profile inherits X4 dimensions despite using the smaller framebuffer.
board = header.with_name("BoardConfig.h")
source = board.read_text()
x3 = "DisplayController::UC8253, 0, {.up = 4, .down = 5, .left = 1, .right = 2}};"
if x3 in source:
    board.write_text(source.replace(x3, x3[:-2] + ", {}, 792, 528};"))

# TLS record reservation is a firmware-only heap optimization.
http = header.with_name("SecureHttpClient.h")
source = http.read_text()
anchor = "  void setInsecure() {}"
if "setReserveFullRecord(" not in source:
    if source.count(anchor) != 1:
        raise RuntimeError("Review simulator SecureHttpClient compatibility before building")
    http.write_text(source.replace(anchor, anchor + "\n  void setReserveFullRecord(bool) {}"))
