#pragma once
#include "core/shape_path.h"

// The speed ring and the limit sign that slides out from behind it, in UI units, relative to
// the top left of a kWidth x kHeight box with the ring at its right end.
namespace gauge {

inline constexpr float kRadius = 51;      // the dark disc
inline constexpr float kSignTravel = 66;  // sign centre: from the ring's to this far left
inline constexpr float kWidth = 147;
inline constexpr float kHeight = 2 * kRadius;
inline constexpr float kCentreX = kWidth - kRadius;
inline constexpr float kCentreY = kRadius;
inline constexpr float kFullMph = 120;  // the ring is full

// The text over it: font sizes (a point is one UI unit) and how far the middle of each line is
// from the ring's centre.
inline constexpr int kNumberPoints = 40;
inline constexpr int kWideNumberPoints = 32;  // three digits
inline constexpr int kUnitPoints = 20;
inline constexpr float kNumberRise = 7;
inline constexpr float kUnitDrop = 22;

struct Look {
  float mph = 0;  // how far the bar goes, whatever the units on screen
  int limit = 0;  // the number on the sign
  float signOut = 0;  // 0 hidden behind the ring, 1 fully out
  bool over = false;  // faster than the limit: the ring's bar turns pink

  bool operator==(const Look&) const = default;
};

Drawing draw(const Look& look);
void paint(ShapePainter& p, const Look& look);

// Whether going from `a` to `b` is worth repainting.
bool looksDifferent(const Look& a, const Look& b);

}  // namespace gauge
