#include "phone/phone_ui.h"

#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>

#include <pengvin_mod.hpp>

#include "core/settings.h"
#include "game/mod.h"
#include "phone/app_drawing.h"
#include "phone/phone_app.h"
#include "phone/raster.h"
#include "plugin/config.h"
#include "plugin/log.h"

namespace {

std::mutex gMutex;
PhoneApp gApp;
std::string gIni;
std::uint32_t gAppId = 0;

app_drawing::View currentView() {
  const Settings& s = gApp.settings();
  app_drawing::View v;
  v.settings = s;
  v.spot = gApp.spot();
  v.warning = gApp.warning();
  v.signOut = (gApp.limitUsable() && s.limitShow != LimitShow::off) ? 1.0f : 0.0f;
  return v;
}

// Repaints the whole phone screen into 512 x 1024 pixels and hands them to the host. Called
// with the mutex held.
void paintLocked() {
  const pengvin_phone_api_t& phone = pengvin::host->phone;
  if (!phone.paint || !gAppId) return;
  const int width = static_cast<int>(PENGVIN_PHONE_SCREEN_WIDTH);
  const int height = static_cast<int>(PENGVIN_PHONE_SCREEN_HEIGHT);

  // The app's drawing is 864 x 1536 (9:16). The phone's screen is 512 x 1024: fit the width and
  // centre what is shorter. `kTwips` = 20 per UI unit, the unit the drawing's coordinates are in.
  constexpr float kTwips = 20.0f;
  const float scale = static_cast<float>(width) / (app_drawing::kWidth * kTwips);
  const float content = app_drawing::kHeight * kTwips * scale;
  const float top = (static_cast<float>(height) - content) / 2.0f;

  raster::Canvas canvas(width, height, scale, 0, top);
  const app_drawing::View view = currentView();
  for (int i = 0; i < app_drawing::kPieces; ++i) {
    const auto piece = static_cast<app_drawing::Piece>(i);
    if (piece == app_drawing::Piece::dialog && !view.warning) continue;
    canvas.draw(app_drawing::draw(piece, view));
  }
  const raster::Frame frame = canvas.resolve();
  phone.paint(phone.ctx, gAppId, frame.rgba.data(), frame.rgba.size());
}

bool mapPress(std::uint32_t press, Button& button) {
  switch (press) {
    case PENGVIN_PHONE_UP: button = Button::up; return true;
    case PENGVIN_PHONE_DOWN: button = Button::down; return true;
    case PENGVIN_PHONE_LEFT: button = Button::left; return true;
    case PENGVIN_PHONE_RIGHT: button = Button::right; return true;
    case PENGVIN_PHONE_ACCEPT:
    case PENGVIN_PHONE_FIRST: button = Button::select; return true;
    case PENGVIN_PHONE_BACK:
    case PENGVIN_PHONE_SECOND: button = Button::back; return true;
    default: return false;
  }
}

void onOpened(std::uintptr_t) {
  std::lock_guard<std::mutex> lock(gMutex);
  gApp.open(modSettings());
  paintLocked();
}

bool onPress(std::uintptr_t, std::uint32_t press, bool) {
  Button button;
  if (!mapPress(press, button)) return true;
  std::lock_guard<std::mutex> lock(gMutex);
  const PhoneApp::Result r = gApp.press(button);
  if (r.changed) {
    modSetSettings(gApp.settings());
    saveConfig(gIni, gApp.settings());
  }
  if (r.leave) return false;
  paintLocked();
  return true;
}

void onClosed(std::uintptr_t, std::uint32_t why) {
  std::lock_guard<std::mutex> lock(gMutex);
  char line[64];
  std::snprintf(line, sizeof line, "phone app closed (%u)", static_cast<unsigned>(why));
  logLine(line);
}

}  // namespace

bool phoneUiStart(const std::string& iniPath) {
  const pengvin_phone_api_t& phone = pengvin::host->phone;
  if (!phone.add) return false;
  gIni = iniPath;

  // The tile's icon: the sign on a dark disc, 144 x 144.
  const int iconSide = static_cast<int>(app_drawing::kIconSize);
  raster::Canvas icon(iconSide, iconSide, 1.0f / 20.0f, 0, 0);
  icon.draw(app_drawing::drawIcon());
  const raster::Frame frame = icon.resolve();

  pengvin_phone_app_t app{};
  app.size = sizeof app;
  app.flags = 0;
  app.key = pengvin::utf8("speedometer");
  app.name = pengvin::utf8("Speedometer");
  app.icon = frame.rgba.data();
  app.icon_width = static_cast<std::uint32_t>(iconSide);
  app.icon_height = static_cast<std::uint32_t>(iconSide);
  app.title_icon = 0;
  app.title_app = 0;
  app.reserved = 0;
  app.on_opened = &onOpened;
  app.on_press = &onPress;
  app.on_closed = &onClosed;
  app.user = 0;
  app.on_rotated = nullptr;

  gAppId = phone.add(phone.ctx, &app);
  if (!gAppId) {
    logLine("the phone did not take the app");
    return false;
  }
  logLine("phone app added");
  return true;
}
