#pragma once
#include <string>

// The Speedometer app on PengVIn's in-game phone: a tile on the home screen that opens the
// settings page (units, speed limit sign, simplified speedometer, update rate). Settings apply
// at once and are saved to the ini. Call once from pengvin_mod_entry, after the host is adopted.
// False when the phone takes no apps.
bool phoneUiStart(const std::string& iniPath);
