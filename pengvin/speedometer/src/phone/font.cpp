#include "phone/font.h"

#include <algorithm>
#include <cstdint>
#include <span>

namespace {

struct FontGlyph {
  char16_t ch;
  std::int16_t advance;
  std::int16_t contours;
  std::uint16_t first;  // in the steps
};
#include "phone/font_data.inc"
constexpr float kUnitsPerEm = 2048;

struct Face {
  std::span<const FontGlyph> glyphs;
  const std::int16_t* steps;
};
Face face(Weight w) {
  if (w == Weight::bold) return {kBoldGlyphs, kBoldSteps};
  return {kRegularGlyphs, kRegularSteps};
}

const FontGlyph* find(const Face& f, char16_t c) {
  const auto it = std::ranges::find(f.glyphs, c, &FontGlyph::ch);
  return it == f.glyphs.end() ? nullptr : &*it;
}

}  // namespace

bool hasGlyph(char16_t c) { return find(face(Weight::regular), c) && find(face(Weight::bold), c); }

float textWidth(std::u16string_view text, float size, Weight weight) {
  const Face f = face(weight);
  float units = 0;
  for (const char16_t c : text)
    if (const FontGlyph* g = find(f, c)) units += g->advance;
  return units * size / kUnitsPerEm;
}

void drawText(ShapePainter& p, std::u16string_view text, float x, float baseline, float size,
              Weight weight) {
  const Face f = face(weight);
  const float k = size / kUnitsPerEm;
  for (const char16_t c : text) {
    const FontGlyph* g = find(f, c);
    if (!g) continue;
    const std::int16_t* s = f.steps + g->first;
    const auto px = [&](std::int16_t v) { return x + v * k; };
    const auto py = [&](std::int16_t v) { return baseline + v * k; };
    for (int contour = 0; contour < g->contours; ++contour) {
      int steps = *s++;
      p.move(px(s[0]), py(s[1]));
      for (s += 2; steps > 0; --steps) {
        if (*s++ == 0) {
          p.line(px(s[0]), py(s[1]));
          s += 2;
        } else {
          p.quad(px(s[0]), py(s[1]), px(s[2]), py(s[3]));
          s += 4;
        }
      }
    }
    x += g->advance * k;
  }
}
