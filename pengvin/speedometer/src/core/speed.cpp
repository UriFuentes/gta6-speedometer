#include "core/speed.h"

#include <algorithm>
#include <cmath>

int speedFromMps(float mps, Units units) {
  constexpr float kRestMps = 0.14f;
  constexpr float kMphPerMps = 2.2369363f, kKmhPerMps = 3.6f;
  if (!std::isfinite(mps) || mps < kRestMps) return 0;
  const float perMps = units == Units::kmh ? kKmhPerMps : kMphPerMps;
  return static_cast<int>(std::lround(std::min(mps * perMps, 999.0f)));
}

const char* unitText(Units units) { return units == Units::kmh ? "km/h" : "mph"; }

std::string speedText(int speed, Units units) {
  return std::to_string(speed) + " " + unitText(units);
}

std::optional<float> SpeedSampler::sample(std::uint64_t nowMs, std::optional<float> mps,
                                          std::uint32_t everyMs) {
  if (!mps || !held_ || nowMs - heldMs_ >= everyMs) {
    held_ = mps;
    heldMs_ = nowMs;
  }
  return held_;
}
