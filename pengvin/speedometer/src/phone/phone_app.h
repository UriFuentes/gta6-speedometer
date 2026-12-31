#pragma once
#include <cstdint>

#include "core/settings.h"

enum class Button : std::uint8_t { up, down, left, right, select, back };

// What can have the focus.
enum class Spot : std::uint8_t {
  back, mph, kmh, limitDynamic, limitAlways, limitOff, simple, instant, oneSecond, twoSeconds,
  keep, use  // the battery warning
};

// The settings page: what the buttons do to the settings and the focus. No drawing, no game.
class PhoneApp {
 public:
  void open(const Settings& now);
  // The settings changed elsewhere (the ini file).
  void sync(const Settings& now);

  struct Result {
    bool changed = false;  // the settings
    bool leave = false;    // back to the home screen
  };
  Result press(Button b);

  const Settings& settings() const { return settings_; }
  Spot spot() const { return spot_; }
  bool warning() const { return warning_; }
  bool limitUsable() const { return !settings_.simple; }

 private:
  void move(int rows, int columns);
  Result select();
  Spot rateSpot() const;

  Settings settings_;
  Spot spot_ = Spot::mph;
  bool warning_ = false;
};
