#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "core/gauge.h"
#include "core/limit_sign.h"
#include "core/settings.h"
#include "game/win64.h"

// The game's own functions the ring needs. Plain pointers so tests can stand in for them.
// The first ten are the title's (Win64) code; the last three are this mod's own callbacks.
struct RingFns {
  void* (PG_WIN64 *newShape)();
  void* (PG_WIN64 *newText)();
  std::uint8_t (PG_WIN64 *insertChild)(void* panel, void* child, std::uint32_t index);
  void (PG_WIN64 *markDirty)(void* widget, std::uint32_t flags);
  void (PG_WIN64 *setVisible)(void* widget, std::uint8_t visible);
  void (PG_WIN64 *setText)(void* widget, const char* text);
  void (PG_WIN64 *invalidateLayout)(void* widget);
  void* (PG_WIN64 *heapEnter)(void* saved, std::uint32_t heap);  // writes the previous heap to `saved`
  void (PG_WIN64 *heapLeave)(std::uintptr_t saved);
  void* (PG_WIN64 *heapAlloc)(std::uint64_t align, std::uint64_t size);
  bool (*adopt)(std::uintptr_t shape);  // makes a shape widget paint the gauge
  void (*setLook)(const gauge::Look& look);
  std::uint32_t (*paintCount)();
};

// Shows the speed ring in the minimap's bottom right corner with three widgets of its own: the
// painted gauge, the number and its unit. They are added to the minimap's frame once, belong to
// it from then on, and are only hidden and shown after that. The game's widgets are read,
// never changed. One instance; call it from the minimap's own thread only.
class RingHud {
 public:
  using LogFn = std::function<void(const std::string&)>;
  RingHud(const RingFns& fns, LogFn log) : fns_(fns), log_(std::move(log)) {}

  // Before the game's minimap tick. `mps`: speed to show, or nothing to hide the ring.
  // False: the ring is not wanted or cannot be used here, show the speed some other way.
  bool tick(std::uintptr_t minimap, std::optional<float> mps, float limitMps,
            const Settings& settings, std::uint64_t nowMs);

 private:
  struct Label {
    std::uintptr_t widget = 0;
    std::string text;
    std::int16_t points = 0;
  };
  struct Slot {
    std::uintptr_t minimap = 0;
    std::uintptr_t panel = 0;  // the frame the widgets are in
    std::uintptr_t ring = 0;
    Label number, unit;
    LimitSign sign;
    Units units = Units::mph;
    gauge::Look look;
    bool shown = false;
    std::uint8_t onScreen = 0;  // the ring's own "shown" flag, a tick ago
    bool failed = false;
    bool painted = false;
    std::uint32_t paintsBefore = 0;
    std::uint64_t lastMs = 0;
    std::uint64_t unseenMs = 0;  // how long it should have been on screen without being
    std::uint64_t textMs = 0;
    int shownSpeed = -1;
    int loggedLimit = 0;
  };

  Slot* slotFor(std::uintptr_t minimap, bool create);
  bool attach(Slot& s, std::uintptr_t panel, std::uintptr_t gameText);
  void bind(Slot& s, std::uintptr_t panel, const std::uintptr_t (&widgets)[3]);
  void place(std::uintptr_t widget, float right, float bottom);
  void setLabel(Label& l, const std::string& text, int points);
  void centre(const Label& l, float right, float bottom);
  void show(Slot& s, bool visible);
  bool working(Slot& s, std::uint64_t nowMs);
  void say(const std::string& line) const { if (log_) log_(line); }

  RingFns fns_;
  LogFn log_;
  std::array<Slot, 4> slots_{};
};
