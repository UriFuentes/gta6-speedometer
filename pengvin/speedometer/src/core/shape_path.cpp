#include "core/shape_path.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <numbers>
#include <span>
#include <utility>

namespace {

constexpr float kTwips = 20.0f;

// Path bytes.
constexpr std::uint8_t kNewLayer = 0, kNewPath = 1, kMove = 2, kLine = 3, kQuad = 4, kEndPath = 6;
// Small style indices are stored shifted; the low two bits say how many bytes follow.
constexpr std::uint8_t styleIndex(std::size_t i) { return static_cast<std::uint8_t>(i << 2); }

// Glyph strokes on a grid ten units high, y down. M/L: x y. Q: cx cy x y.
// A: cx cy rx ry from to, in degrees.
struct Step {
  char op;
  float a[6];
};
struct Glyph {
  char ch;
  float width;
  const Step* steps;
  std::size_t count;
};

constexpr Step k0[]{{'M', {0, 3}}, {'A', {3, 3, 3, 3, 180, 360}}, {'A', {3, 7, 3, 3, 0, 180}},
                    {'L', {0, 3}}};
constexpr Step k1[]{{'M', {0, 2.2f}}, {'L', {2.6f, 0}}, {'L', {2.6f, 10}}};
constexpr Step k2[]{{'A', {3, 3, 3, 3, 190, 395}}, {'L', {0, 10}}, {'L', {6, 10}}};
constexpr Step k3[]{{'A', {3, 2.4f, 2.6f, 2.4f, 205, 450}}, {'A', {3, 7.4f, 3, 2.6f, 270, 515}}};
constexpr Step k4[]{{'M', {4.6f, 10}}, {'L', {4.6f, 0}}, {'L', {0, 7}}, {'L', {6.2f, 7}}};
constexpr Step k5[]{{'M', {5.6f, 0}}, {'L', {1, 0}}, {'L', {0.6f, 4.6f}},
                    {'A', {2.9f, 6.8f, 3.1f, 3.2f, 222, 515}}};
constexpr Step k6[]{{'M', {4.8f, 0}}, {'Q', {0, 2.2f, 0, 7}}, {'A', {3, 7, 3, 3, 180, 540}}};
constexpr Step k7[]{{'M', {0, 0}}, {'L', {6, 0}}, {'L', {2, 10}}};
constexpr Step k8[]{{'A', {3, 2.4f, 2.5f, 2.4f, 90, 450}}, {'A', {3, 7.4f, 3, 2.6f, 270, 630}}};
constexpr Step k9[]{{'M', {1.2f, 10}}, {'Q', {6, 7.8f, 6, 3}}, {'A', {3, 3, 3, 3, 0, 360}}};
constexpr Step kL[]{{'M', {0, 0}}, {'L', {0, 10}}, {'L', {4.8f, 10}}};
constexpr Step ki[]{{'M', {0, 3.4f}}, {'L', {0, 10}}, {'M', {0, 0.2f}}, {'L', {0, 0.4f}}};
constexpr Step km[]{{'M', {0, 3.4f}}, {'L', {0, 10}},
                    {'M', {0, 5.6f}}, {'A', {2, 5.6f, 2, 2.2f, 180, 360}}, {'L', {4, 10}},
                    {'M', {4, 5.6f}}, {'A', {6, 5.6f, 2, 2.2f, 180, 360}}, {'L', {8, 10}}};
constexpr Step kt[]{{'M', {1.6f, 1.2f}}, {'L', {1.6f, 8.4f}}, {'Q', {1.6f, 10, 3.6f, 10}},
                    {'M', {0, 3.6f}}, {'L', {3.6f, 3.6f}}};

#define GLYPH(c, w, s) Glyph{c, w, s, std::size(s)}
constexpr Glyph kGlyphs[]{GLYPH('0', 6, k0), GLYPH('1', 2.6f, k1), GLYPH('2', 6, k2),
                          GLYPH('3', 6, k3), GLYPH('4', 6.2f, k4), GLYPH('5', 6, k5),
                          GLYPH('6', 6, k6), GLYPH('7', 6, k7),    GLYPH('8', 6, k8),
                          GLYPH('9', 6, k9), GLYPH('L', 4.8f, kL), GLYPH('i', 0, ki),
                          GLYPH('m', 8, km), GLYPH('t', 3.6f, kt)};
#undef GLYPH

const Glyph* glyph(char c) {
  const auto it = std::find_if(std::begin(kGlyphs), std::end(kGlyphs),
                               [&](const Glyph& g) { return g.ch == c; });
  return it == std::end(kGlyphs) ? nullptr : it;
}

}  // namespace

void ShapePainter::op(std::uint8_t code) { d_.bytes.push_back(code); }

void ShapePainter::coords(float x, float y) {
  const float v[2]{(originX_ + x * scale_) * kTwips, (originY_ + y * scale_) * kTwips};
  std::uint8_t b[sizeof v];
  std::memcpy(b, v, sizeof v);
  d_.bytes.insert(d_.bytes.end(), std::begin(b), std::end(b));
}

void ShapePainter::layer(std::uint32_t fillArgb, std::uint32_t strokeArgb, float strokeWidth) {
  endPath();
  style_[0] = style_[2] = 0;
  if (fillArgb) {
    d_.fills.push_back(fillArgb);
    style_[0] = styleIndex(d_.fills.size());  // 1-based
  }
  if (strokeArgb && strokeWidth > 0) {
    d_.strokes.push_back({strokeWidth * scale_ * kTwips, strokeArgb});
    style_[2] = styleIndex(d_.strokes.size());
  }
  filled_ = fillArgb != 0;
  newLayer_ = true;
}

void ShapePainter::endPath() {
  if (!open_) return;
  if (filled_ && (x_ != startX_ || y_ != startY_)) line(startX_, startY_);
  op(kEndPath);
  open_ = false;
}

void ShapePainter::move(float x, float y) {
  endPath();
  if (newLayer_) op(kNewLayer);
  newLayer_ = false;
  op(kNewPath);
  d_.bytes.insert(d_.bytes.end(), std::begin(style_), std::end(style_));
  op(kMove);
  coords(x, y);
  startX_ = x_ = x;
  startY_ = y_ = y;
  open_ = true;
}

void ShapePainter::line(float x, float y) {
  op(kLine);
  coords(x, y);
  x_ = x;
  y_ = y;
}

void ShapePainter::quad(float cx, float cy, float x, float y) {
  op(kQuad);
  coords(cx, cy);
  coords(x, y);
  x_ = x;
  y_ = y;
}

void ShapePainter::cubic(float ax, float ay, float bx, float by, float x, float y) {
  constexpr int kParts = 6;
  const float x0 = x_, y0 = y_;
  // The curve's point and slope at t; each part becomes the quad through the same two ends.
  const auto at = [](float p0, float a, float b, float p1, float t) {
    const float u = 1 - t;
    return u * u * u * p0 + 3 * u * u * t * a + 3 * u * t * t * b + t * t * t * p1;
  };
  const auto slope = [](float p0, float a, float b, float p1, float t) {
    const float u = 1 - t;
    return 3 * u * u * (a - p0) + 6 * u * t * (b - a) + 3 * t * t * (p1 - b);
  };
  for (int i = 0; i < kParts; ++i) {
    const float t = static_cast<float>(i) / kParts, n = static_cast<float>(i + 1) / kParts;
    const float reach = (n - t) / 4;
    const auto middle = [&](float p0, float a, float b, float p1) {
      return (at(p0, a, b, p1, t) + at(p0, a, b, p1, n)) / 2 +
             reach * (slope(p0, a, b, p1, t) - slope(p0, a, b, p1, n));
    };
    quad(middle(x0, ax, bx, x), middle(y0, ay, by, y), at(x0, ax, bx, x, n), at(y0, ay, by, y, n));
  }
}

void ShapePainter::arc(float cx, float cy, float rx, float ry, float fromDeg, float toDeg) {
  constexpr float kRad = std::numbers::pi_v<float> / 180.0f;
  const int parts = std::max(1, static_cast<int>(std::ceil(std::abs(toDeg - fromDeg) / 45.0f)));
  const float step = (toDeg - fromDeg) * kRad / static_cast<float>(parts);
  const float reach = 1.0f / std::cos(step / 2);  // where the tangents of a part meet
  float a = fromDeg * kRad;
  const float sx = cx + rx * std::cos(a), sy = cy + ry * std::sin(a);
  if (!open_)
    move(sx, sy);
  else if (std::hypot(sx - x_, sy - y_) > 0.01f)
    line(sx, sy);
  for (int i = 0; i < parts; ++i, a += step)
    quad(cx + rx * reach * std::cos(a + step / 2), cy + ry * reach * std::sin(a + step / 2),
         cx + rx * std::cos(a + step), cy + ry * std::sin(a + step));
}

void ShapePainter::roundedRect(float x, float y, float w, float h, float r) {
  move(x + r, y);
  arc(x + w - r, y + r, r, r, 270, 360);
  arc(x + w - r, y + h - r, r, r, 0, 90);
  arc(x + r, y + h - r, r, r, 90, 180);
  arc(x + r, y + r, r, r, 180, 270);
}

void ShapePainter::text(std::string_view s, float centreX, float top, float height, float gap) {
  const float k = height / 10.0f;
  float width = -gap;
  for (char c : s)
    if (const Glyph* g = glyph(c)) width += g->width * k + gap;
  float x = centreX - width / 2;
  for (char c : s) {
    const Glyph* g = glyph(c);
    if (!g) continue;
    endPath();
    for (const Step& t : std::span(g->steps, g->count)) {
      const float* a = t.a;
      if (t.op == 'M') move(x + a[0] * k, top + a[1] * k);
      if (t.op == 'L') line(x + a[0] * k, top + a[1] * k);
      if (t.op == 'Q') quad(x + a[0] * k, top + a[1] * k, x + a[2] * k, top + a[3] * k);
      if (t.op == 'A') arc(x + a[0] * k, top + a[1] * k, a[2] * k, a[3] * k, a[4], a[5]);
    }
    x += g->width * k + gap;
  }
}

Drawing ShapePainter::finish() {
  endPath();
  return std::exchange(d_, {});
}
