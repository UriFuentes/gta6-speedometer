#pragma once
#include <string_view>

#include "core/shape_path.h"

// Text as filled outlines, for the phone app. Only the characters in tools/make-phone-font.py
// exist; others are skipped.
enum class Weight { regular, bold };

float textWidth(std::u16string_view text, float size, Weight weight);
// Adds the letters to the painter's current layer, from `x` on, standing on `baseline`.
void drawText(ShapePainter& p, std::u16string_view text, float x, float baseline, float size,
              Weight weight);
bool hasGlyph(char16_t c);
