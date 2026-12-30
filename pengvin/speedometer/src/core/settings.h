#pragma once
#include <cstdint>

#include "core/layout.h"
#include "core/speed.h"

// Everything the player can change. The defaults are what a new install does.
struct Settings {
  Margins margins;
  Units units = Units::mph;
  bool limitPopup = true;      // the speed limit sign; the pink bar does not depend on it
  bool simple = false;         // only "57 mph" as text, no ring
  std::uint32_t updateMs = 0;  // how long a speed stays on screen; 0 = every frame

  bool operator==(const Settings&) const = default;
};
