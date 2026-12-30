#include "core/gauge.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace gauge {
namespace {

constexpr std::uint32_t kDisc = 0x121016, kInk = 0xFF121016, kPlate = 0xFFF9F9F9;
constexpr std::uint32_t kTrack = 0xFF48444F, kTeal = 0xFF23E6CF, kPink = 0xFFFF5F98;
constexpr float kRingRadius = 45, kRingWidth = 6, kFrom = 135, kSweep = 270;
constexpr float kSignW = 54, kSignH = 63;

void sign(ShapePainter& p, int limit, float out) {
  const float cx = kCentreX - kSignTravel * out;
  const float top = kCentreY - kSignH / 2;
  // The ring covers the sign's right end: centre the lettering in what is left of the plate.
  const float textX = cx - 5.3f;
  p.layer(kPlate, kInk, 3);
  p.roundedRect(cx - kSignW / 2, top, kSignW, kSignH, 9);
  p.layer(0, kInk, 2.1f);
  p.text("Limit", textX, top + 10, 10.5f, 3.6f);
  const std::string digits = std::to_string(limit);
  const bool wide = digits.size() > 2;
  p.layer(0, kInk, wide ? 3.2f : 4.4f);
  p.text(digits, textX, top + (wide ? 32.5f : 31), wide ? 16.0f : 20.0f, wide ? 4.8f : 7);
}

}  // namespace

Drawing draw(const Look& look) {
  ShapePainter p;
  paint(p, look);
  return p.finish();
}

void paint(ShapePainter& p, const Look& look) {
  const float out = std::clamp(look.signOut, 0.0f, 1.0f);
  if (out > 0 && look.limit > 0) sign(p, look.limit, out);
  // See-through as designed, but solid while the sign is behind it.
  const auto alpha = static_cast<std::uint32_t>(std::lround(255 * (0.9f + 0.1f * std::min(1.0f, out * 4))));
  p.layer(alpha << 24 | kDisc);
  p.circle(kCentreX, kCentreY, kRadius);
  p.layer(0, kTrack, kRingWidth);
  p.arc(kCentreX, kCentreY, kRingRadius, kRingRadius, kFrom, kFrom + kSweep);
  const float full = std::clamp(look.mph / kFullMph, 0.0f, 1.0f);
  if (full > 0.004f) {
    p.layer(0, look.over ? kPink : kTeal, kRingWidth);
    p.arc(kCentreX, kCentreY, kRingRadius, kRingRadius, kFrom, kFrom + kSweep * full);
  }
}

bool looksDifferent(const Look& a, const Look& b) {
  if (a.signOut != b.signOut) return true;
  if (b.signOut > 0 && a.limit != b.limit) return true;
  if (a.over != b.over) return true;
  const float x = std::min(a.mph, kFullMph), y = std::min(b.mph, kFullMph);
  return std::abs(x - y) >= 0.25f || (y == 0) != (x == 0);
}

}  // namespace gauge
