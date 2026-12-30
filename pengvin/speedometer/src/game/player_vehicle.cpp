#include "game/player_vehicle.h"

#include <cmath>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

bool paused(std::uintptr_t base) {
  std::uintptr_t p = 0;
  std::uint8_t flag = 0;
  if (readAt(base + rva::kPauseA, p) && readAt(p + 1, flag) && (flag & 1)) return true;
  std::uint32_t state = 0;
  return readAt(base + rva::kPauseB, p) && readAt(p + 0x10, state) && state == 4;
}

bool isAircraft(std::uint8_t type) { return type < 7 && ((0x62u >> type) & 1); }

struct Vec3 {
  float x, y, z;
};

float speedOf(std::uintptr_t veh) {
  std::uintptr_t inst = 0, body = 0;
  std::uint8_t flags = 0;
  if (!readAt(veh + 0x38, inst) || !readAt(inst + 0x1A, flags) || (flags & 0x20)) return 0;
  Vec3 v{};
  // An awake body keeps its velocity in the collider; otherwise use the instance's own copy.
  const bool ok = (readAt(inst + 0x28, body) && readAt(body + 0x80, v)) ||
                  (readAt(inst + 0x20, body) && readAt(body + 0xD0, v));
  if (!ok) return 0;
  const float s = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  return std::isfinite(s) ? s : 0;
}

}  // namespace

std::optional<float> readPlayerVehicleSpeed(std::uintptr_t base) {
  std::uintptr_t veh = 0;
  std::uint32_t handle = 0;
  std::uint8_t type = 0;
  if (!readAt(base + rva::kPlayerVehicle, veh) || !readAt(veh + 0x9C, handle) ||
      !readAt(veh + 0xFA, type))
    return std::nullopt;
  if ((handle & 0x3E0000) != 0x40000 || isAircraft(type) || paused(base)) return std::nullopt;
  return speedOf(veh);
}
