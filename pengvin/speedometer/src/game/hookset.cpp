#include "game/hookset.h"

#include <pengvin_mod.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "game/vodka_owned.h"
#include "plugin/log.h"

bool HookSet::install(std::uintptr_t base, std::size_t imageSize,
                      std::span<const HookSpec> specs) {
  if (initialised_ || specs.empty() || !pengvin::host) return false;

  // Phase 1: pure checks, nothing is touched.
  for (const HookSpec& s : specs) {
    if (std::ranges::find(kVodkaOwnedRvas, s.rva) != kVodkaOwnedRvas.end()) {
      logLine("hook refused: VODKA-owned rva " + std::to_string(s.rva));
      return false;
    }
    if (s.prologue.empty() || !s.detour) {
      logLine("hook refused: empty prologue or null detour at rva " + std::to_string(s.rva));
      return false;
    }
    if (static_cast<std::uint64_t>(s.rva) + s.prologue.size() > imageSize) {
      logLine("hook refused: rva out of image range " + std::to_string(s.rva));
      return false;
    }
    if (std::memcmp(reinterpret_cast<const void*>(base + s.rva), s.prologue.data(),
                    s.prologue.size()) != 0) {
      logLine("hook refused: prologue mismatch at rva " + std::to_string(s.rva));
      return false;
    }
  }

  // Phase 2: install each detour through the host's chained-detour API (a status code comes
  // back instead of a bare bool). The host writes the trampoline into the caller's slot before
  // the jump goes live, so `s.original` points straight at the global the detour reads.
  const pengvin_detours_api_t& detours = pengvin::host->detours;
  initialised_ = true;
  for (const HookSpec& s : specs) {
    pengvin_detour_desc_t d{};
    d.size = sizeof d;
    d.flags = 0;
    d.target = base + s.rva;
    // The prologue slice is 16 bytes, often ending inside an instruction (e.g. a cmp with a
    // disp32 tail). The decoder needs whole instructions, so let it read them itself
    // (`expected == NULL`); the bytes were already verified against the prologue above.
    d.expected = nullptr;
    d.expected_len = 0;
    d.detour = reinterpret_cast<std::uintptr_t>(s.detour);
    d.out_original = reinterpret_cast<std::uintptr_t*>(s.original);
    std::uint64_t handle = 0;
    const std::uint32_t st = detours.install(detours.ctx, &d, &handle);
    if (st != PENGVIN_HOOK_OK) {
      char line[160];
      std::snprintf(line, sizeof line, "detour install failed at rva %u (status %u)",
                    s.rva, st);
      logLine(line);
      char hex[80];
      std::snprintf(hex, sizeof hex, "bytes: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x",
                    reinterpret_cast<const unsigned char*>(base + s.rva)[0],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[1],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[2],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[3],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[4],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[5],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[6],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[7],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[8],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[9],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[10],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[11],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[12],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[13],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[14],
                    reinterpret_cast<const unsigned char*>(base + s.rva)[15]);
      logLine(hex);
      removeAll();
      return false;
    }
    handles_.push_back(handle);
    targets_.push_back(reinterpret_cast<void*>(base + s.rva));
  }
  return true;
}

// System-DLL API hooks were only used by the Windows phone app; a PengVIn port of that app
// would be a native phone app instead.
std::size_t HookSet::installApis(std::span<const ApiHookSpec> specs, std::span<bool> ok) {
  for (std::size_t i = 0; i < specs.size() && i < ok.size(); ++i) ok[i] = false;
  return 0;
}

bool HookSet::removeAll() {
  if (!initialised_) return true;
  bool ok = true;
  if (pengvin::host) {
    const pengvin_detours_api_t& detours = pengvin::host->detours;
    for (std::uint64_t h : handles_) ok = detours.remove(detours.ctx, h) == PENGVIN_HOOK_OK && ok;
  }
  handles_.clear();
  targets_.clear();
  initialised_ = false;
  return ok;
}
