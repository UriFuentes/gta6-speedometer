#pragma once
#include <cstdint>
#include <optional>

// Speed in m/s of the vehicle the player is in, or nothing when on foot, when the game is
// paused, or in an aircraft (the game shows its altimeter there). Reads game memory only.
std::optional<float> readPlayerVehicleSpeed(std::uintptr_t imageBase);
