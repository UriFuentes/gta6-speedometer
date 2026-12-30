#pragma once
#include <cstdint>
#include <optional>
#include <string>

enum class Units : std::uint8_t { mph, kmh };

// Metres per second -> the whole number to show (0..999). Creep below 0.14 m/s and
// anything that is not a finite number shows as 0.
int speedFromMps(float metresPerSecond, Units units);

// "mph" or "km/h"
const char* unitText(Units units);

// "57 mph"
std::string speedText(int speed, Units units);

// Holds each speed for a while, for the slower update rates.
class SpeedSampler {
 public:
  // No speed passes through at once, and so does the first one after it.
  std::optional<float> sample(std::uint64_t nowMs, std::optional<float> mps, std::uint32_t everyMs);

 private:
  std::optional<float> held_;
  std::uint64_t heldMs_ = 0;
};
