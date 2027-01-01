"""Compile the production tail geometry; run with python3 test/test_atelier_tail.py."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src/components/themes/lyra/LyraTheme.cpp").read_text()
scaler = source.split("void drawScaledIcon(", 1)[1].split("\n}\n}  // namespace", 1)[0]
scaler = "void drawScaledIcon(" + scaler + "\n}\n"
tail = source.split("void sectionDots(", 1)[1].split("\n}\n\nint sectionHeader", 1)[0]
tail = "void sectionDots(" + tail + "\n}\n"

harness = r"""
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <tuple>
#include "components/icons/lemur_tail.h"
#include "components/icons/lemur_tail_base.h"

enum Color : uint8_t { Clear, White, LightGray, DarkGray, Black };
struct Rect { int x, y, width, height; };
struct GfxRenderer {
  int screenWidth;
  int safeRight;
  mutable int inkRight = 0;
  int getScreenWidth() const { return screenWidth; }
  void getOrientedViewableTRBL(int* top, int* right, int* bottom, int* left) const {
    *top = 0;
    *right = safeRight;
    *bottom = 0;
    *left = 0;
  }
  void fillRectDither(int x, int, int width, int, Color) const { inkRight = std::max(inkRight, x + width); }
};
namespace Atelier {
""" + scaler + tail + r"""
}

int main() {
  for (const auto& test : {std::tuple<int, int, int, Rect>{552, 8, 544, {28, 100, 496, 130}},
                           {768, 24, 744, {16, 100, 728, 130}},
                           {768, 16, 752, {16, 100, 728, 130}}}) {
    GfxRenderer renderer{std::get<0>(test), std::get<1>(test)};
    Atelier::sectionDots(renderer, std::get<3>(test));
    assert(renderer.inkRight == std::get<2>(test));
  }
}
"""

with tempfile.TemporaryDirectory() as work:
    binary = Path(work) / "atelier-tail"
    source_path = Path(work) / "atelier-tail.cpp"
    source_path.write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-I", str(ROOT / "src"), str(source_path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("Atelier tail viewable bounds: PASS")
