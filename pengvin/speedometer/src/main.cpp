// Speedometer for PengVIn — port of UriFuentes/gta6-speedometer (MIT, see LICENSE).
// A native Linux mod built on the pengvin-mod C++ SDK. The two minimap hooks and the
// game-function calls run with the title's Win64 calling convention (ms_abi).
#include <pengvin_mod.hpp>

#include <chrono>
#include <filesystem>

#include "game/image.h"
#include "game/mod.h"
#include "plugin/config.h"
#include "plugin/log.h"

namespace {

#if defined(SPEEDOMETER_LIMIT_SIGN)
constexpr Style kStyle = Style::ringWithLimitSign;
#else
constexpr Style kStyle = Style::ring;
#endif
#if defined(SPEEDOMETER_KMH)
constexpr Units kUnits = Units::kmh;
#else
constexpr Units kUnits = Units::mph;
#endif

// Without the phone app the units are the version's own, whatever the ini says.
Settings load(const std::filesystem::path& ini) {
  Settings s = loadConfig(ini);
  s.units = kUnits;
  return s;
}

// The host wants a tick callback; the mod itself does all its work from its minimap hooks.
std::uint32_t idle() { return 1000; }

}  // namespace

extern "C" PENGVIN_MOD_EXPORT bool pengvin_mod_entry(const pengvin_host_api_t* host,
                                                      pengvin_mod_callbacks_t* callbacks) {
  if (!pengvin::detail::adopt(host, callbacks)) return false;
  logLine("Speedometer 0.5.0 (PengVIn port) loading");
  const auto img = findTitleImage(std::chrono::seconds(0));
  if (!img) {
    logLine("GTA VI 1.0.2.1 not found: mod idle");
    return false;
  }
  const std::filesystem::path ini = pengvin::ini_path;
  writeDefaultConfig(ini, false);
  if (!modStart(*img, kStyle, load(ini))) return false;
  return pengvin::start_tick(host, callbacks, idle);
}
