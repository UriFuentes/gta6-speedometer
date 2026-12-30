#pragma once
#include <cstdint>

#include "game/win64.h"

struct RoadFns {
  std::uintptr_t (PG_WIN64 *vehicleRoute)(std::uint32_t entityId);  // 0 if the vehicle has none
  std::uintptr_t (PG_WIN64 *routeRoadNode)(std::uintptr_t route);   // 0 if not on a road
};

// Speed limit, in m/s, of the road the player's vehicle is on: the road whose name the HUD
// shows. 0 when there is none.
float readRoadLimitMps(std::uintptr_t imageBase, const RoadFns& fns);

float halfToFloat(std::uint16_t half);
