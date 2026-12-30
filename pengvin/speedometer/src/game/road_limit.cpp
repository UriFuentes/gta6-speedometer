#include "game/road_limit.h"

#include <pengvin_mod.hpp>

#include <cmath>
#include <limits>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

// The game's own read-only lookups, guarded through the host's fault-guarded Win64 call.
std::uintptr_t call1(std::uintptr_t fn, std::uint64_t arg) {
  if (!fn || !pengvin::host) return 0;
  const std::uint64_t args[1] = {arg};
  std::uint64_t rax = 0;
  std::uint32_t signal = 0;
  if (!pengvin::host->memory.call_win64(fn, args, 1, &rax, &signal)) return 0;
  return static_cast<std::uintptr_t>(rax);
}

std::uintptr_t findNode(const RoadFns& fns, std::uint32_t id) {
  const std::uintptr_t route = call1(reinterpret_cast<std::uintptr_t>(fns.vehicleRoute), id);
  return route ? call1(reinterpret_cast<std::uintptr_t>(fns.routeRoadNode), route) : 0;
}

}  // namespace

float halfToFloat(std::uint16_t h) {
  const int exponent = (h >> 10) & 31, fraction = h & 1023;
  const float sign = (h & 0x8000) ? -1.0f : 1.0f;
  if (exponent == 31) return std::numeric_limits<float>::quiet_NaN();  // infinity too: no use here
  return sign * (exponent ? std::ldexp(1024.0f + fraction, exponent - 25)
                          : std::ldexp(static_cast<float>(fraction), -24));
}

float readRoadLimitMps(std::uintptr_t base, const RoadFns& fns) {
  std::uintptr_t veh = 0;
  std::uint32_t id = 0;
  if (!readAt(base + rva::kPlayerVehicle, veh) || !readAt(veh + 0x9C, id)) return 0;
  const std::uintptr_t node = findNode(fns, id);
  std::uint8_t flags = 0;
  std::uint16_t limit = 0;
  if (!node || !readAt(node + road_node::kFlags, flags) || (flags & road_node::kNoStreet) ||
      !readAt(node + road_node::kSpeedLimit, limit))
    return 0;
  const float mps = halfToFloat(limit);
  return std::isfinite(mps) && mps > 0 ? mps : 0;
}
