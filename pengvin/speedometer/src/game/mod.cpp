#include "game/mod.h"

#include <pengvin_mod.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <optional>

#include "game/addresses.h"
#include "game/gauge_render.h"
#include "game/hookset.h"
#include "game/minimap_driver.h"
#include "game/player_vehicle.h"
#include "game/ring_hud.h"
#include "game/road_limit.h"
#include "plugin/log.h"

namespace {

using MinimapFn = void (PG_WIN64 *)(void*);

std::uintptr_t gBase = 0;
MinimapFn gOrigTick = nullptr;
MinimapFn gOrigAltimeter = nullptr;
std::atomic<Settings> gSettings{};
bool gHasLimitSign = false;  // this version of the mod
SpeedSampler gSampler;
std::optional<MinimapDriver> gDriver;  // the plain text: chosen, or where the ring cannot be used
std::optional<RingHud> gRing;
RoadFns gRoad{};
HookSet gHooks;

static std::uint64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

PG_WIN64 void onMinimapTick(void* cm) {
  const auto addr = reinterpret_cast<std::uintptr_t>(cm);
  Settings settings = gSettings.load(std::memory_order_relaxed);
  settings.limitPopup = settings.limitPopup && gHasLimitSign;
  const std::uint64_t now = nowMs();
  std::optional<float> mps = gSampler.sample(now, readPlayerVehicleSpeed(gBase), settings.updateMs);
  if (gRing) {
    const float limit = mps ? readRoadLimitMps(gBase, gRoad) : 0;
    if (gRing->tick(addr, mps, limit, settings, now)) mps.reset();
  }
  gDriver->beginTick(addr, mps, settings, now);
  gOrigTick(cm);
  gDriver->endTick(addr);
}

PG_WIN64 void onUpdateAltimeter(void* cm) {
  if (!gDriver->updateAltimeter(reinterpret_cast<std::uintptr_t>(cm))) gOrigAltimeter(cm);
}

template <class F>
F gameFn(const rva::Fn& f) {
  return reinterpret_cast<F>(gBase + f.rva);
}

}  // namespace

void modSetSettings(const Settings& s) { gSettings.store(s, std::memory_order_relaxed); }
Settings modSettings() { return gSettings.load(std::memory_order_relaxed); }

bool modStart(const ImageInfo& image, Style style, const Settings& settings) {
  gBase = image.base;
  gHasLimitSign = style == Style::ringWithLimitSign;
  modSetSettings(settings);
  for (const rva::Fn& f : rva::kAll) {
    rva::Bytes16 live;
    std::memcpy(live.data(), reinterpret_cast<const void*>(gBase + f.rva), live.size());
    if (!codeMatches(live, f.bytes)) {
      char b[96];
      std::snprintf(b, sizeof b, "unexpected code at rva 0x%08X: mod idle", f.rva);
      logLine(b);
      return false;
    }
  }
  gDriver.emplace(
      GameFns{gameFn<void (PG_WIN64 *)(void*, const char*)>(rva::kSetText),
              gameFn<void (PG_WIN64 *)(void*, std::uint8_t)>(rva::kSetVisible),
              gameFn<void (PG_WIN64 *)(void*, std::uint8_t)>(rva::kSetHorizonHidden),
              gameFn<void (PG_WIN64 *)(void*, std::uint8_t, std::uint32_t)>(rva::kSetShowAltimeter),
              gameFn<void (PG_WIN64 *)(void*)>(rva::kInvalidateLayout)},
      [](const std::string& s) { logLine(s); });
  const RenderFns render{gameFn<void (PG_WIN64 *)(void*, void*)>(rva::kWidgetRender),
                         gameFn<std::uint8_t (PG_WIN64 *)(void*)>(rva::kNodeValid),
                         gameFn<void (PG_WIN64 *)(void*, std::uint64_t)>(rva::kReserveBytes),
                         gameFn<void (PG_WIN64 *)(void*, void*, std::uint64_t)>(rva::kGrowFills),
                         gameFn<void (PG_WIN64 *)(void*, void*, std::uint64_t)>(rva::kGrowStrokes),
                         gameFn<void (PG_WIN64 *)(void*, void*)>(rva::kSetNodePath),
                         gBase + rva::kShapeAllocator,
                         gBase + rva::kPathVtable};
  if (gaugeRenderInit(render, gBase + rva::kShapeVtable, gBase + rva::kShapeRender.rva)) {
    gRoad = {gameFn<std::uintptr_t (PG_WIN64 *)(std::uint32_t)>(rva::kVehicleRoute),
             gameFn<std::uintptr_t (PG_WIN64 *)(std::uintptr_t)>(rva::kRouteRoadNode)};
    gRing.emplace(RingFns{gameFn<void* (PG_WIN64 *)()>(rva::kNewShape), gameFn<void* (PG_WIN64 *)()>(rva::kNewText),
                          gameFn<std::uint8_t (PG_WIN64 *)(void*, void*, std::uint32_t)>(rva::kInsertChild),
                          gameFn<void (PG_WIN64 *)(void*, std::uint32_t)>(rva::kMarkDirty),
                          gameFn<void (PG_WIN64 *)(void*, std::uint8_t)>(rva::kSetVisible),
                          gameFn<void (PG_WIN64 *)(void*, const char*)>(rva::kSetText),
                          gameFn<void (PG_WIN64 *)(void*)>(rva::kInvalidateLayout),
                          gameFn<void* (PG_WIN64 *)(void*, std::uint32_t)>(rva::kHeapEnter),
                          gameFn<void (PG_WIN64 *)(std::uintptr_t)>(rva::kHeapLeave),
                          gameFn<void* (PG_WIN64 *)(std::uint64_t, std::uint64_t)>(rva::kHeapAlloc),
                          &gaugeRenderAdopt, &gaugeRenderSet, &gaugeRenderCount},
                  [](const std::string& s) { logLine(s); });
  } else {
    logLine("shape widgets not as expected: using the plain text");
  }
  const std::array specs{
      HookSpec{rva::kMinimapTick.rva, rva::kMinimapTick.bytes,
               reinterpret_cast<void*>(&onMinimapTick), reinterpret_cast<void**>(&gOrigTick)},
      HookSpec{rva::kUpdateAltimeter.rva, rva::kUpdateAltimeter.bytes,
               reinterpret_cast<void*>(&onUpdateAltimeter),
               reinterpret_cast<void**>(&gOrigAltimeter)}};
  if (!gHooks.install(gBase, image.size, specs)) {
    logLine("hooks not installed: mod idle");
    return false;
  }
  logLine("hooks installed");
  return true;
}
