#include "game/minimap_driver.h"

#include <algorithm>
#include <cstdio>

#include "core/speed.h"
#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

constexpr std::uint64_t kTextIntervalMs = 50;  // readable digits, fewer relayouts
constexpr int kReportAfterTicks = 90;

void* ptr(std::uintptr_t a) { return reinterpret_cast<void*>(a); }

bool readPlacement(std::uintptr_t w, Placement& p) {
  float m[4];
  if (!readAt(w + widget::kMargins, m) || !readAt(w + widget::kHAlign, p.hAlign)) return false;
  p.left = m[0];
  p.top = m[1];
  p.right = m[2];
  p.bottom = m[3];
  return true;
}

bool writePlacement(std::uintptr_t w, const Placement& p) {
  const float m[4] = {p.left, p.top, p.right, p.bottom};
  return writeAt(w + widget::kMargins, m) && writeAt(w + widget::kHAlign, p.hAlign);
}

std::uintptr_t parentOf(std::uintptr_t w) {
  std::uintptr_t p = 0;
  return readAt(w + widget::kParent, p) ? p : 0;
}

// The aircraft arrow beside the text.
std::uintptr_t findArrow(std::uintptr_t panel) {
  std::uint32_t count = 0;
  std::uintptr_t children = 0;
  if (!readAt(panel + widget::kChildCount, count) || !readAt(panel + widget::kChildren, children))
    return 0;
  for (std::uint32_t i = 0; i < std::min(count, 16u); ++i) {
    std::uintptr_t c = 0;
    std::uint32_t hash = 0;
    if (readAt(children + i * 8ull, c) && readAt(c + widget::kNameHash, hash) &&
        (hash == widget::kHashPanArrow || hash == widget::kHashPanArrowCased))
      return c;
  }
  return 0;
}

std::string describe(const char* name, std::uintptr_t w) {
  Placement p;
  std::uint32_t modes[2]{}, vAlign = 0, hash = 0;
  float pos[2]{}, size[2]{};
  if (!w || !readPlacement(w, p) || !readAt(w + widget::kSizeModes, modes) ||
      !readAt(w + widget::kVAlign, vAlign) || !readAt(w + widget::kPosition, pos) ||
      !readAt(w + widget::kSize, size) || !readAt(w + widget::kNameHash, hash))
    return std::string(name) + " unreadable";
  char b[256];
  std::snprintf(b, sizeof b,
                "%s #%08X align %u/%u modes %u/%u margins L%.1f T%.1f R%.1f B%.1f "
                "pos %.1f,%.1f size %.1fx%.1f",
                name, hash, p.hAlign, vAlign, modes[0], modes[1], p.left, p.top, p.right,
                p.bottom, pos[0], pos[1], size[0], size[1]);
  return b;
}

}  // namespace

MinimapDriver::Slot* MinimapDriver::slotFor(std::uintptr_t minimap, bool create) {
  for (Slot& s : slots_)
    if (s.minimap == minimap) return &s;
  if (!create) return nullptr;
  for (Slot& s : slots_) {
    if (s.owned) continue;
    s = Slot{};
    s.minimap = minimap;
    return &s;
  }
  return nullptr;
}

void MinimapDriver::beginTick(std::uintptr_t minimap, std::optional<float> mps,
                              const Settings& settings, std::uint64_t nowMs) {
  std::uint32_t mode = 0;
  std::uint8_t enabled = 0;
  if (!readAt(minimap + minimap::kMode, mode) ||
      !readAt(minimap + minimap::kAltimeterEnabled, enabled))
    return;
  if (mode == 2) mps.reset();  // the full map
  Slot* s = slotFor(minimap, mps.has_value());
  if (!s) return;
  s->mps = mps;
  s->margins = settings.margins;
  if (s->units != settings.units) {
    s->units = settings.units;
    s->shown = -1;
    s->top = 0;
  }
  s->nowMs = nowMs;
  // The game skips the altimeter update unless this is set; raise it for this tick only.
  s->raisedFlag = (mps || s->owned) && enabled == 0 &&
                  writeAt(minimap + minimap::kAltimeterEnabled, std::uint8_t{1});
}

void MinimapDriver::endTick(std::uintptr_t minimap) {
  Slot* s = slotFor(minimap, false);
  if (!s || !s->raisedFlag) return;
  s->raisedFlag = false;
  writeAt(minimap + minimap::kAltimeterEnabled, std::uint8_t{0});
}

bool MinimapDriver::updateAltimeter(std::uintptr_t minimap) {
  Slot* s = slotFor(minimap, false);
  if (!s) return false;
  if (s->mps && show(*s)) return true;
  if (s->owned) release(*s);
  if (!s->raisedFlag) return false;  // really enabled: the game takes over
  // Only on because of us: do what the game does when the altimeter is off.
  std::uintptr_t vp = 0;
  if (readAt(minimap + minimap::kViewport, vp) && vp) fns_.setHorizonHidden(ptr(vp), 1);
  fns_.setShowAltimeter(ptr(minimap + minimap::kShowAltimeter), 0, 0);
  return true;
}

void MinimapDriver::bind(Slot& s, std::uintptr_t text) {
  // A different widget means the old ones may be gone: forget them, never write to them.
  s.text = MovedWidget{text};
  s.panel = MovedWidget{parentOf(text)};
  s.arrow = s.panel.ptr ? findArrow(s.panel.ptr) : 0;
  if (s.arrow && !(readAt(s.arrow + widget::kFlag153, s.arrowFlag153) &&
                   readAt(s.arrow + widget::kVisible, s.arrowVisible)))
    s.arrow = 0;
  s.shown = -1;
  s.reportIn = kReportAfterTicks;
  report("game layout", s);
}

bool MinimapDriver::show(Slot& s) {
  std::uintptr_t vp = 0, text = 0;
  if (!readAt(s.minimap + minimap::kViewport, vp) || !vp ||
      !readAt(s.minimap + minimap::kAltimeterText, text) || !text)
    return false;
  if (!s.owned || s.text.ptr != text || s.panel.ptr != parentOf(text)) bind(s, text);

  fns_.setHorizonHidden(ptr(vp), 1);
  if (s.arrow) {
    writeAt(s.arrow + widget::kFlag153, std::uint8_t{0});
    fns_.setVisible(ptr(s.arrow), 0);
  }

  // The panel holds the text and the arrow; mirror both so it does not matter which of the
  // two carries the margins.
  const bool panelMoved = s.panel.ptr && move(s.panel, s.margins, true);
  const bool textMoved = move(s.text, s.margins, s.panel.ptr == 0);
  if (panelMoved) fns_.invalidateLayout(ptr(s.panel.ptr));
  if (textMoved) fns_.invalidateLayout(ptr(text));

  const int speed = speedFromMps(*s.mps, s.units);
  std::uint8_t dirty = 0;
  readAt(s.minimap + minimap::kAltimeterDirty, dirty);
  if (dirty || s.shown < 0 ||
      (speed != s.shown && s.nowMs - s.textMs >= kTextIntervalMs)) {
    fns_.setText(ptr(text), speedText(speed, s.units).c_str());
    writeAt(s.minimap + minimap::kAltimeterDirty, std::uint8_t{0});
    s.shown = speed;
    s.textMs = s.nowMs;
  }
  fns_.setShowAltimeter(ptr(s.minimap + minimap::kShowAltimeter), 1, 0);

  if (!s.owned) s.top = 0;
  s.top = std::max(s.top, speed);
  s.owned = true;
  if (s.reportIn > 0 && --s.reportIn == 0) report("speed layout", s);
  return true;
}

void MinimapDriver::release(Slot& s) {
  s.owned = false;
  s.shown = -1;
  std::uintptr_t text = 0;
  // Only touch the widgets if they are still the ones on this minimap.
  if (readAt(s.minimap + minimap::kAltimeterText, text) && text == s.text.ptr) {
    restore(s.text);
    if (s.panel.ptr && parentOf(text) == s.panel.ptr) {
      restore(s.panel);
      if (s.arrow && findArrow(s.panel.ptr) == s.arrow) {
        writeAt(s.arrow + widget::kFlag153, s.arrowFlag153);
        fns_.setVisible(ptr(s.arrow), s.arrowVisible);
      }
    }
  }
  s.text = {};
  s.panel = {};
  s.arrow = 0;
  writeAt(s.minimap + minimap::kAltimeterDirty, std::uint8_t{1});
  if (log_) log_("speed hidden, altimeter given back; top speed shown " + speedText(s.top, s.units));
}

bool MinimapDriver::move(MovedWidget& w, const Margins& m, bool outer) {
  Placement now;
  if (!readPlacement(w.ptr, now)) return false;
  if (!w.moved || !(now == w.applied)) w.original = now;  // first time, or the game reset it
  const Placement want = toBottomRight(w.original, m, outer);
  w.applied = want;
  w.moved = true;
  return !(now == want) && writePlacement(w.ptr, want);
}

void MinimapDriver::restore(MovedWidget& w) {
  Placement now;
  if (!w.moved || !readPlacement(w.ptr, now) || !(now == w.applied)) return;
  if (writePlacement(w.ptr, w.original)) fns_.invalidateLayout(ptr(w.ptr));
}

void MinimapDriver::report(const char* when, const Slot& s) {
  if (!log_) return;
  const std::uintptr_t outer = s.panel.ptr ? parentOf(s.panel.ptr) : 0;
  log_(std::string(when) + ": " + describe("text", s.text.ptr));
  log_(std::string(when) + ": " + describe("panel", s.panel.ptr));
  log_(std::string(when) + ": " + describe("container", outer));
  log_(std::string(when) + ": arrow " + (s.arrow ? "found" : "not found"));
}
