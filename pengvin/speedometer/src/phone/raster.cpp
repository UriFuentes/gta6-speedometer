#include "phone/raster.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace raster {
namespace {

// The path byte codes of core/shape_path.h.
constexpr std::uint8_t kNewLayer = 0, kNewPath = 1, kMove = 2, kLine = 3, kQuad = 4, kEndPath = 6;

float readFloat(const std::uint8_t* b, std::size_t at) {
  float v;
  std::memcpy(&v, b + at, sizeof v);
  return v;
}

// Signed area, twice: positive for one winding, negative for the other.
float twiceArea(const std::vector<Point>& p) {
  float a = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const auto& q = p[(i + 1) % p.size()];
    a += p[i].x * q.y - q.x * p[i].y;
  }
  return a;
}

}  // namespace

Canvas::Canvas(int width, int height, float scale, float originX, float originY, int supersample)
    : outWidth_(width),
      outHeight_(height),
      supersample_(std::max(1, supersample)),
      scale_(scale * static_cast<float>(supersample_)),
      originX_(originX * static_cast<float>(supersample_)),
      originY_(originY * static_cast<float>(supersample_)) {
  width_ = width * supersample_;
  height_ = height * supersample_;
  px_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_) * 4, 0);
}

void Canvas::draw(const Drawing& drawing) {
  const std::uint8_t* b = drawing.bytes.data();
  const std::size_t n = drawing.bytes.size();

  const auto toPixel = [&](float x, float y) {
    return Point{x * scale_ + originX_, y * scale_ + originY_};
  };

  std::vector<Point> cur;
  int fillIndex = 0, strokeIndex = 0;

  const auto flush = [&] {
    if (cur.size() >= 2) {
      if (fillIndex > 0 && static_cast<std::size_t>(fillIndex) <= drawing.fills.size())
        fill({cur}, drawing.fills[static_cast<std::size_t>(fillIndex) - 1]);
      if (strokeIndex > 0 && static_cast<std::size_t>(strokeIndex) <= drawing.strokes.size())
        stroke(cur, drawing.strokes[static_cast<std::size_t>(strokeIndex) - 1]);
    }
    cur.clear();
  };

  std::size_t i = 0;
  while (i < n) {
    const std::uint8_t op = b[i++];
    if (op == kNewLayer) continue;
    if (op == kNewPath) {
      flush();
      if (i + 3 > n) break;
      // One style byte each: fill index and stroke index, 1-based, shifted left twice.
      fillIndex = b[i] >> 2;
      strokeIndex = b[i + 2] >> 2;
      i += 3;
      continue;
    }
    if (op == kMove || op == kLine) {
      if (i + 8 > n) break;
      const float x = readFloat(b, i), y = readFloat(b, i + 4);
      i += 8;
      if (op == kMove) {
        flush();
        cur.push_back(toPixel(x, y));
      } else if (!cur.empty()) {
        cur.push_back(toPixel(x, y));
      }
      continue;
    }
    if (op == kQuad) {
      if (i + 16 > n) break;
      const float cx = readFloat(b, i), cy = readFloat(b, i + 4);
      const float x = readFloat(b, i + 8), y = readFloat(b, i + 12);
      i += 16;
      if (cur.empty()) continue;
      const Point p0 = cur.back();
      const Point c = toPixel(cx, cy);
      const Point p1 = toPixel(x, y);
      constexpr int kSteps = 8;
      for (int k = 1; k <= kSteps; ++k) {
        const float t = static_cast<float>(k) / kSteps, u = 1 - t;
        cur.push_back({u * u * p0.x + 2 * u * t * c.x + t * t * p1.x,
                       u * u * p0.y + 2 * u * t * c.y + t * t * p1.y});
      }
      continue;
    }
    if (op == kEndPath) {
      flush();
      continue;
    }
    break;  // an op this renderer does not know: draw no more of this one
  }
  flush();
}

void Canvas::fill(const std::vector<std::vector<Point>>& contours, std::uint32_t argb) {
  struct Edge {
    float y0, y1, x, dxdy;
    int dir;
  };
  std::vector<Edge> edges;
  float minY = 1e30f, maxY = -1e30f;
  for (const auto& poly : contours) {
    if (poly.size() < 3) continue;
    for (std::size_t i = 0; i < poly.size(); ++i) {
      const Point& a = poly[i];
      const Point& b = poly[(i + 1) % poly.size()];
      if (a.y == b.y) continue;
      Edge e;
      if (a.y < b.y) {
        e = {a.y, b.y, a.x, (b.x - a.x) / (b.y - a.y), 1};
      } else {
        e = {b.y, a.y, b.x, (a.x - b.x) / (a.y - b.y), -1};
      }
      edges.push_back(e);
      minY = std::min(minY, e.y0);
      maxY = std::max(maxY, e.y1);
    }
  }
  if (edges.empty()) return;

  struct Cross {
    float x;
    int dir;
  };
  std::vector<Cross> hits;

  const int yStart = std::max(0, static_cast<int>(std::floor(minY)));
  const int yEnd = std::min(height_, static_cast<int>(std::ceil(maxY)));
  for (int y = yStart; y < yEnd; ++y) {
    const float yc = static_cast<float>(y) + 0.5f;
    hits.clear();
    for (const Edge& e : edges)
      if (yc >= e.y0 && yc < e.y1) hits.push_back({e.x + (yc - e.y0) * e.dxdy, e.dir});
    if (hits.size() < 2) continue;
    std::sort(hits.begin(), hits.end(), [](const Cross& a, const Cross& b) { return a.x < b.x; });

    int winding = 0;
    float spanStart = 0;
    bool inSpan = false;
    for (const Cross& c : hits) {
      const int before = winding;
      winding += c.dir;
      if (before == 0 && winding != 0) {
        inSpan = true;
        spanStart = c.x;
      } else if (before != 0 && winding == 0 && inSpan) {
        const int xa = static_cast<int>(std::ceil(spanStart - 0.5f));
        const int xb = static_cast<int>(std::ceil(c.x - 0.5f));
        if (xb > xa) blend(y, xa, xb, argb);
        inSpan = false;
      }
    }
  }
}

void Canvas::stroke(const std::vector<Point>& poly, const Drawing::Stroke& s) {
  const float w = s.width * scale_;
  if (w <= 0.02f) return;
  const float r = w / 2;

  std::vector<std::vector<Point>> shapes;
  const auto addPolygon = [&](std::vector<Point> p) {
    if (twiceArea(p) < 0) std::reverse(p.begin(), p.end());
    shapes.push_back(std::move(p));
  };

  // Round ends and joins: a disc at every point.
  constexpr int kSides = 16;
  for (const Point& p : poly) {
    std::vector<Point> disc;
    disc.reserve(kSides);
    for (int k = 0; k < kSides; ++k) {
      const float a = 2 * 3.14159265358979f * static_cast<float>(k) / kSides;
      disc.push_back({p.x + r * std::cos(a), p.y + r * std::sin(a)});
    }
    addPolygon(std::move(disc));
  }
  // A rectangle for each segment.
  for (std::size_t i = 0; i + 1 < poly.size(); ++i) {
    const Point& a = poly[i];
    const Point& b = poly[i + 1];
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) continue;
    const float nx = -dy / len * r, ny = dx / len * r;
    addPolygon({{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}});
  }
  fill(shapes, s.argb);
}

void Canvas::blend(int y, int xa, int xb, std::uint32_t argb) {
  const int a = static_cast<int>(argb >> 24);
  if (a == 0) return;
  const int sr = static_cast<int>((argb >> 16) & 0xFF) * a / 255;
  const int sg = static_cast<int>((argb >> 8) & 0xFF) * a / 255;
  const int sb = static_cast<int>(argb & 0xFF) * a / 255;
  const int keep = 255 - a;
  xa = std::max(0, xa);
  xb = std::min(width_, xb);
  if (xb <= xa) return;
  std::uint8_t* p = px_.data() + (static_cast<std::size_t>(y) * width_ + xa) * 4;
  for (int x = xa; x < xb; ++x, p += 4) {
    p[0] = static_cast<std::uint8_t>(std::min(255, sr + p[0] * keep / 255));
    p[1] = static_cast<std::uint8_t>(std::min(255, sg + p[1] * keep / 255));
    p[2] = static_cast<std::uint8_t>(std::min(255, sb + p[2] * keep / 255));
    p[3] = static_cast<std::uint8_t>(std::min(255, a + p[3] * keep / 255));
  }
}

Frame Canvas::resolve() {
  Frame f;
  f.width = outWidth_;
  f.height = outHeight_;
  f.rgba.assign(static_cast<std::size_t>(outWidth_) * outHeight_ * 4, 0);
  const int n = supersample_ * supersample_;
  for (int y = 0; y < outHeight_; ++y) {
    for (int x = 0; x < outWidth_; ++x) {
      int acc[4] = {0, 0, 0, 0};
      for (int dy = 0; dy < supersample_; ++dy) {
        const std::uint8_t* row =
            px_.data() + (static_cast<std::size_t>(y * supersample_ + dy) * width_ +
                          x * supersample_) * 4;
        for (int dx = 0; dx < supersample_; ++dx)
          for (int c = 0; c < 4; ++c) acc[c] += row[dx * 4 + c];
      }
      const int a = (acc[3] + n / 2) / n;
      std::uint8_t* o = f.rgba.data() + (static_cast<std::size_t>(y) * outWidth_ + x) * 4;
      if (a == 0) continue;
      o[3] = static_cast<std::uint8_t>(a);
      for (int c = 0; c < 3; ++c) {
        const int premult = (acc[c] + n / 2) / n;
        o[c] = static_cast<std::uint8_t>(std::min(255, premult * 255 / a));
      }
    }
  }
  px_.clear();
  return f;
}

}  // namespace raster
