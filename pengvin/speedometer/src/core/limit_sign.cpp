#include "core/limit_sign.h"

#include <algorithm>
#include <cmath>

std::optional<int> postedLimitFromMps(float mps, Units units) {
  if (!std::isfinite(mps) || mps <= 0 || mps > 90) return std::nullopt;
  const int mph = static_cast<int>(std::lround(mps * 2.23694f / 5)) * 5;
  if (mph <= 0) return std::nullopt;
  return units == Units::kmh ? static_cast<int>(std::lround(mph * 1.609344f)) : mph;
}

void LimitSign::update(std::uint64_t nowMs, int speed, std::optional<int> limit,
                       Units units, bool always) {
  const std::uint64_t dt = lastMs_ ? std::min<std::uint64_t>(nowMs - lastMs_, 100) : 0;
  lastMs_ = nowMs;

  const int now = limit.value_or(0);
  if (now != candidate_) {
    candidate_ = now;
    candidateMs_ = nowMs;
  }
  const std::uint64_t age = nowMs - candidateMs_;
  if (candidate_ && (!known_ || age >= kNewLimitMs)) {
    limit_ = candidate_;
    known_ = true;
  } else if (!candidate_ && age >= kGapMs) {
    known_ = false;
  }

  const bool faster = known_ && speed > limit_;
  if (faster) overMs_ = nowMs;
  over_ = faster || (known_ && over_ && nowMs - overMs_ < kOverHoldMs);

  const int near = units == Units::kmh ? kNearKmh : kNearMph;
  const bool wanted = known_ && (always || (speed > 0 && speed >= limit_ - near));
  if (wanted) wantedMs_ = nowMs;
  shown_ = wanted || (shown_ && nowMs - wantedMs_ < kHoldMs);

  const float step = static_cast<float>(dt) / static_cast<float>(kSlideMs);
  position_ = std::clamp(position_ + (shown_ ? step : -step), 0.0f, 1.0f);
}

float LimitSign::out() const {
  const float rest = 1 - position_;
  return 1 - rest * rest * rest;
}
