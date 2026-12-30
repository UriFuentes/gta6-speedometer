#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "core/settings.h"
#include "game/win64.h"

// The game's own functions the driver calls. Plain pointers so tests can stand in for them.
// The title is Win64 code: its function pointers need the Microsoft x64 calling convention.
struct GameFns {
  void (PG_WIN64 *setText)(void* widget, const char* text);
  void (PG_WIN64 *setVisible)(void* widget, std::uint8_t visible);
  void (PG_WIN64 *setHorizonHidden)(void* viewport, std::uint8_t hidden);
  void (PG_WIN64 *setShowAltimeter)(void* flag, std::uint8_t show, std::uint32_t unused);
  void (PG_WIN64 *invalidateLayout)(void* widget);
};

// Shows the speed in the minimap's altimeter text, which the game only uses in aircraft, and
// moves that text to the bottom right while it does. Everything it changes is put back when
// the game needs the text again. One instance; call it from the minimap's own thread only.
class MinimapDriver {
 public:
  using LogFn = std::function<void(const std::string&)>;
  MinimapDriver(const GameFns& fns, LogFn log) : fns_(fns), log_(std::move(log)) {}

  // Around the game's minimap tick. `mps`: speed to show, or nothing to leave the text alone.
  void beginTick(std::uintptr_t minimap, std::optional<float> mps, const Settings& settings,
                 std::uint64_t nowMs);
  void endTick(std::uintptr_t minimap);

  // In place of the game's altimeter update. False: run the game's own.
  bool updateAltimeter(std::uintptr_t minimap);

 private:
  struct MovedWidget {
    std::uintptr_t ptr = 0;
    Placement original;
    Placement applied;
    bool moved = false;
  };
  struct Slot {
    std::uintptr_t minimap = 0;
    std::optional<float> mps;
    std::uint64_t nowMs = 0;
    Margins margins;
    Units units = Units::mph;
    bool raisedFlag = false;  // we set "altimeter enabled" for this tick
    bool owned = false;       // the text shows our speed
    MovedWidget text;
    MovedWidget panel;
    std::uintptr_t arrow = 0;
    std::uint8_t arrowFlag153 = 0;
    std::uint8_t arrowVisible = 1;
    int shown = -1;  // the number on screen
    int top = 0;
    std::uint64_t textMs = 0;
    int reportIn = 0;  // ticks until the settled layout is logged
  };

  Slot* slotFor(std::uintptr_t minimap, bool create);
  void bind(Slot& s, std::uintptr_t text);
  bool show(Slot& s);
  void release(Slot& s);
  bool move(MovedWidget& w, const Margins& m, bool outer);
  void restore(MovedWidget& w);
  void report(const char* when, const Slot& s);

  GameFns fns_;
  LogFn log_;
  std::array<Slot, 4> slots_{};
};
