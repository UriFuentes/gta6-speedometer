#include "phone/phone_app.h"

#include <algorithm>
#include <vector>

void PhoneApp::open(const Settings& now) {
  settings_ = now;
  spot_ = Spot::mph;
  warning_ = false;
}

void PhoneApp::sync(const Settings& now) {
  if (now == settings_) return;
  settings_ = now;
  if (warning_ && !settings_.updateMs) {
    warning_ = false;
    spot_ = Spot::instant;
  }
  const bool onLimit =
      spot_ == Spot::limitDynamic || spot_ == Spot::limitAlways || spot_ == Spot::limitOff;
  if (onLimit && !limitUsable()) spot_ = Spot::simple;
}

Spot PhoneApp::rateSpot() const {
  if (!settings_.updateMs) return Spot::instant;
  return settings_.updateMs == 1000 ? Spot::oneSecond : Spot::twoSeconds;
}

PhoneApp::Result PhoneApp::press(Button b) {
  switch (b) {
    case Button::up: move(-1, 0); break;
    case Button::down: move(1, 0); break;
    case Button::left: move(0, -1); break;
    case Button::right: move(0, 1); break;
    case Button::select: return select();
    case Button::back:
      if (!warning_) return {.leave = true};
      warning_ = false;
      spot_ = rateSpot();
      break;
  }
  return {};
}

void PhoneApp::move(int rows, int columns) {
  std::vector<std::vector<Spot>> grid;
  if (warning_) {
    grid = {{Spot::keep, Spot::use}};
  } else {
    grid = {{Spot::back}, {Spot::mph, Spot::kmh}};
    if (limitUsable()) grid.push_back({Spot::limitDynamic, Spot::limitAlways, Spot::limitOff});
    grid.push_back({Spot::simple});
    grid.push_back({Spot::instant, Spot::oneSecond, Spot::twoSeconds});
  }
  int row = 0, column = 0;
  for (int r = 0; r < static_cast<int>(grid.size()); ++r)
    if (const auto it = std::ranges::find(grid[r], spot_); it != grid[r].end()) {
      row = r;
      column = static_cast<int>(it - grid[r].begin());
    }
  row = std::clamp(row + rows, 0, static_cast<int>(grid.size()) - 1);
  column = std::clamp(column + columns, 0, static_cast<int>(grid[row].size()) - 1);
  spot_ = grid[row][column];
}

PhoneApp::Result PhoneApp::select() {
  const Settings before = settings_;
  switch (spot_) {
    case Spot::back: return {.leave = true};
    case Spot::mph: settings_.units = Units::mph; break;
    case Spot::kmh: settings_.units = Units::kmh; break;
    case Spot::limitDynamic: settings_.limitShow = LimitShow::dynamic; break;
    case Spot::limitAlways: settings_.limitShow = LimitShow::always; break;
    case Spot::limitOff: settings_.limitShow = LimitShow::off; break;
    case Spot::simple: settings_.simple = !settings_.simple; break;
    case Spot::oneSecond: settings_.updateMs = 1000; break;
    case Spot::twoSeconds: settings_.updateMs = 2000; break;
    case Spot::instant:
      // It is the default and says nothing; coming back to it asks first.
      if (settings_.updateMs) {
        warning_ = true;
        spot_ = Spot::keep;
      }
      break;
    case Spot::use: settings_.updateMs = 0; [[fallthrough]];
    case Spot::keep:
      warning_ = false;
      spot_ = rateSpot();
      break;
  }
  return {.changed = !(settings_ == before)};
}
