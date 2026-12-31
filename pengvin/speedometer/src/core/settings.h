#pragma once
#include <cstdint>

#include "core/layout.h"
#include "core/speed.h"

// When the speed limit sign is out: near or over the limit, whenever the road has one, or never.
enum class LimitShow : std::uint8_t { dynamic, always, off };

// Everything the player can change. The defaults are what a new install does.
struct Settings {
  Margins margins;
  Units units = Units::mph;
  LimitShow limitShow = LimitShow::dynamic;  // the pink bar does not depend on it
  bool simple = false;         // only "57 mph" as text, no ring
  std::uint32_t updateMs = 0;  // how long a speed stays on screen; 0 = every frame

  bool operator==(const Settings&) const = default;
};
