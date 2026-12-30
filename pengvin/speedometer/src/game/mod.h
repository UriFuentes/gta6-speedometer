#pragma once
#include "core/settings.h"
#include "game/image.h"

enum class Style { ring, ringWithLimitSign };

// Installs the two minimap hooks. False (and nothing changed) if any address does not hold
// the expected code. The hooks stay until the game exits.
bool modStart(const ImageInfo& image, Style style, const Settings& settings);

// Safe from any thread, any time.
void modSetSettings(const Settings& settings);
Settings modSettings();
