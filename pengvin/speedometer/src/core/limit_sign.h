#pragma once
#include <cstdint>
#include <optional>

#include "core/speed.h"

// Posted limit from the road's own metres per second; nothing if it makes no sense. Limits are
// whole fives in mph, so in km/h they are that sign converted (70 mph is 113).
std::optional<int> postedLimitFromMps(float mps, Units units);

// Follows the road's limit. The sign is out within 5 mph (8 km/h) of it or above; `over` is above
// it. With `always` the sign is out for as long as there is a limit. Speeds and limits are the
// numbers on screen; start a new one when the units change.
class LimitSign {
 public:
  void update(std::uint64_t nowMs, int speed, std::optional<int> limit, Units units,
              bool always = false);

  float out() const;  // 0..1, eased
  int limit() const { return limit_; }  // the last one known; 0 none yet
  bool over() const { return over_; }

 private:
  static constexpr int kNearMph = 5, kNearKmh = 8;
  static constexpr std::uint64_t kSlideMs = 220;
  static constexpr std::uint64_t kHoldMs = 700;     // no flapping around the threshold
  static constexpr std::uint64_t kNewLimitMs = 300;  // no flapping at junctions
  // Junctions have no limit of their own (up to 2.2 s seen while driving): keep the last one.
  static constexpr std::uint64_t kGapMs = 3000;
  static constexpr std::uint64_t kOverHoldMs = 300;  // no flicker when driving at the limit

  int limit_ = 0;      // the one on the sign
  bool known_ = false;  // and whether it still holds
  int candidate_ = 0;  // what the road says now
  std::uint64_t candidateMs_ = 0;
  std::uint64_t wantedMs_ = 0;
  std::uint64_t lastMs_ = 0;
  std::uint64_t overMs_ = 0;
  bool shown_ = false;
  bool over_ = false;
  float position_ = 0;
};
