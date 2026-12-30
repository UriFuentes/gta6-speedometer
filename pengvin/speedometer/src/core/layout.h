#pragma once
#include <cstdint>

// The parts of a UI widget's layout this mod changes. Units are the game's own UI units.
struct Placement {
  float left = 0;
  float top = 0;
  float right = 0;
  float bottom = 0;
  std::uint32_t hAlign = 0;

  bool operator==(const Placement&) const = default;
};

inline constexpr std::uint32_t kAlignLeft = 0;
inline constexpr std::uint32_t kAlignRight = 2;

// User tuning. Negative = keep the game's own distance.
struct Margins {
  int right = -1;
  int bottom = -1;

  bool operator==(const Margins&) const = default;
};

// The same spot on the other side: right-aligned, with the left and right margins swapped.
// `outer` marks the widget that carries the user's margins; an inner one then gets none, so
// the distance is not counted twice.
Placement toBottomRight(const Placement& original, const Margins& m, bool outer);
