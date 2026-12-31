#include "game/ring_hud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/speed.h"
#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

// Names for our widgets; any values the game does not use in that frame.
constexpr std::uint32_t kRingName = 0x53504D01, kNumberName = 0x53504D02, kUnitName = 0x53504D03;

// UI units.
constexpr float kDefaultMargin = 93.5f;  // from the frame's edges to the disc
constexpr std::uint8_t kUnitOpacity = 82;

constexpr std::uint64_t kTextIntervalMs = 50;  // readable digits, fewer relayouts
constexpr std::uint64_t kGiveUpMs = 2000;

void* ptr(std::uintptr_t a) { return reinterpret_cast<void*>(a); }

std::uintptr_t parentOf(std::uintptr_t w) {
  std::uintptr_t p = 0;
  return readAt(w + widget::kParent, p) ? p : 0;
}

std::uintptr_t childNamed(std::uintptr_t panel, std::uint32_t name) {
  std::uint32_t count = 0;
  std::uintptr_t children = 0;
  if (!readAt(panel + widget::kChildCount, count) || !readAt(panel + widget::kChildren, children))
    return 0;
  for (std::uint32_t i = 0; i < std::min(count, 256u); ++i) {
    std::uintptr_t c = 0;
    std::uint32_t hash = 0;
    if (readAt(children + i * 8ull, c) && readAt(c + widget::kNameHash, hash) && hash == name)
      return c;
  }
  return 0;
}

void copyField(std::uintptr_t to, std::uintptr_t from, std::uint32_t at, std::size_t n) {
  std::uint8_t buf[64];
  if (n <= sizeof buf && safeRead(buf, from + at, n)) safeWrite(to + at, buf, n);
}

std::array<float, 2> sizeOf(std::uintptr_t w) {
  std::array<float, 2> s{};
  if (!readAt(w + widget::kSize, s) || !std::isfinite(s[0]) || !std::isfinite(s[1])) return {};
  return s;
}

}  // namespace

RingHud::Slot* RingHud::slotFor(std::uintptr_t minimap, bool create) {
  for (Slot& s : slots_)
    if (s.minimap == minimap) return &s;
  if (!create) return nullptr;
  Slot* pick = nullptr;  // an empty one, or else one not in use
  for (Slot& s : slots_)
    if (!s.shown && (!pick || (pick->minimap && !s.minimap))) pick = &s;
  if (pick) {
    *pick = Slot{};
    pick->minimap = minimap;
  }
  return pick;
}

bool RingHud::tick(std::uintptr_t minimap, std::optional<float> mps, float limitMps,
                   const Settings& settings, std::uint64_t nowMs) {
  if (settings.simple) {  // put the ring away; the plain text takes over
    Settings ring = settings;
    ring.simple = false;
    tick(minimap, std::nullopt, 0, ring, nowMs);
    return !mps;
  }
  std::uint32_t mode = 0;
  if (!readAt(minimap + minimap::kMode, mode)) return true;
  if (mode == 2) mps.reset();  // the full map
  Slot* s = slotFor(minimap, mps.has_value());
  if (!s) return !mps;
  if (s->failed) return false;

  std::uintptr_t gameText = 0;
  readAt(minimap + minimap::kAltimeterText, gameText);
  const std::uintptr_t inner = gameText ? parentOf(gameText) : 0;
  const std::uintptr_t panel = inner ? parentOf(inner) : 0;
  // Our widgets live and die with the frame: only touch them while they are still in it.
  const bool present = panel && s->panel == panel && childNamed(panel, kRingName) == s->ring &&
                       childNamed(panel, kNumberName) == s->number.widget &&
                       childNamed(panel, kUnitName) == s->unit.widget && s->ring;
  if (!mps) {
    if (present && s->shown) show(*s, false);
    s->shown = false;
    s->sign = {};
    return true;
  }
  if (!present) {
    if (!panel || !attach(*s, panel, gameText)) {
      say("ring not available on this minimap: using the plain text");
      s->failed = true;
      return false;
    }
  }

  if (s->units != settings.units) {
    s->units = settings.units;
    s->sign = {};
    s->shownSpeed = -1;
    s->loggedLimit = 0;
  }
  const int speed = speedFromMps(*mps, s->units);
  gauge::Look look{.mph = *mps * 2.2369363f};
  s->sign.update(nowMs, speed, postedLimitFromMps(limitMps, s->units), s->units,
                 settings.limitShow == LimitShow::always);
  look.over = s->sign.over();
  if (settings.limitShow != LimitShow::off) {
    look.limit = s->sign.limit();
    look.signOut = s->sign.out();
  }
  if (s->sign.limit() != s->loggedLimit) {
    s->loggedLimit = s->sign.limit();
    say("road limit " + speedText(s->loggedLimit, s->units));
  }
  const bool first = !s->shown;
  // A repaint asked for while the minimap was hidden never happened: ask again.
  std::uint8_t onScreen = 0;
  readAt(s->ring + widget::kShown, onScreen);
  const bool reappeared = onScreen == 1 && s->onScreen != 1;
  s->onScreen = onScreen;
  if (first || reappeared || gauge::looksDifferent(s->look, look)) {
    fns_.setLook(look);
    fns_.markDirty(ptr(s->ring), widget::kDirtyShape);
    s->look = look;
  }
  if (s->shownSpeed < 0 || (speed != s->shownSpeed && nowMs - s->textMs >= kTextIntervalMs)) {
    s->shownSpeed = speed;
    s->textMs = nowMs;
  }
  setLabel(s->number, std::to_string(s->shownSpeed),
           s->shownSpeed > 99 ? gauge::kWideNumberPoints : gauge::kNumberPoints);
  setLabel(s->unit, unitText(s->units), gauge::kUnitPoints);
  const Margins& margins = settings.margins;

  const float right = margins.right < 0 ? kDefaultMargin : static_cast<float>(margins.right);
  const float bottom = margins.bottom < 0 ? kDefaultMargin : static_cast<float>(margins.bottom);
  place(s->ring, right, bottom);
  centre(s->number, right + gauge::kRadius, bottom + gauge::kRadius + gauge::kNumberRise);
  centre(s->unit, right + gauge::kRadius, bottom + gauge::kRadius - gauge::kUnitDrop);

  if (first) {
    s->lastMs = nowMs;
    show(*s, true);
  }
  s->shown = true;
  if (!working(*s, nowMs)) {
    show(*s, false);
    s->shown = false;
    s->failed = true;
    say("ring did not appear: using the plain text");
    return false;
  }
  return true;
}

bool RingHud::attach(Slot& s, std::uintptr_t panel, std::uintptr_t gameText) {
  constexpr std::uint32_t kNames[3]{kRingName, kNumberName, kUnitName};
  std::uintptr_t made[3]{};
  for (int i = 0; i < 3; ++i) made[i] = childNamed(panel, kNames[i]);
  if (made[0] && made[1] && made[2]) {  // added earlier, for a slot since given away
    bind(s, panel, made);
    return true;
  }
  if (made[0] || made[1] || made[2]) return false;  // a failed attempt
  // Make room first and leave the old list allocated, so that nothing going through the list
  // right now is left with freed memory.
  std::uint32_t capacity = 0, count = 0;
  std::uintptr_t children = 0;
  if (!readAt(panel + widget::kChildCapacity, capacity) ||
      !readAt(panel + widget::kChildCount, count) || !readAt(panel + widget::kChildren, children) ||
      count > 4096 || capacity < count)
    return false;

  std::uintptr_t heap = 0;
  fns_.heapEnter(&heap, 0);
  bool room = capacity - count >= 3;
  if (!room) {
    const std::uint32_t bigger = count + 8;
    void* list = fns_.heapAlloc(8, bigger * 8ull);
    if (list && (count == 0 || safeRead(list, reinterpret_cast<std::uintptr_t>(children), count * 8ull))) {
      room = writeAt(panel + widget::kChildren, reinterpret_cast<std::uintptr_t>(list)) &&
             writeAt(panel + widget::kChildCapacity, bigger);
    }
  }
  if (room) {
    made[0] = reinterpret_cast<std::uintptr_t>(fns_.newShape());
    made[1] = reinterpret_cast<std::uintptr_t>(fns_.newText());
    made[2] = reinterpret_cast<std::uintptr_t>(fns_.newText());
  }
  bool ok = made[0] && made[1] && made[2] && fns_.adopt(made[0]);
  for (int i = 0; ok && i < 3; ++i) {
    const std::uintptr_t w = made[i];
    fns_.setVisible(ptr(w), 0);
    writeAt(w + widget::kNameHash, kNames[i]);
    if (i == 0) {
      writeAt(w + widget::kFixedSize, std::array{gauge::kWidth, gauge::kHeight});
      writeAt(w + widget::kSizeModes, std::array<std::uint32_t, 2>{0, 0});
    } else {
      // The look of the game's own minimap text. Fields that own memory are left alone.
      copyField(w, gameText, widget::kLetterSpacing, 8);  // and line spacing
      copyField(w, gameText, widget::kFont, 4);
      copyField(w, gameText, widget::kTextScale, 4);
      copyField(w, gameText, widget::kTextModes, 7);
      copyField(w, gameText, widget::kTextMode2, 1);
      copyField(w, gameText, widget::kColour, 4);
      if (i == 2) writeAt(w + widget::kOpacity, kUnitOpacity);
    }
    ok = fns_.insertChild(ptr(panel), ptr(w), 0xFFFFFFFF) != 0;
  }
  fns_.heapLeave(heap);
  if (!ok) return false;  // whatever got in stays hidden

  writeAt(made[1] + widget::kPointSize, static_cast<std::int16_t>(gauge::kNumberPoints));
  writeAt(made[2] + widget::kPointSize, static_cast<std::int16_t>(gauge::kUnitPoints));
  fns_.markDirty(ptr(made[1]), widget::kDirtyText);
  fns_.markDirty(ptr(made[2]), widget::kDirtyText);
  bind(s, panel, made);
  char b[160];
  std::snprintf(b, sizeof b, "ring added to the minimap frame (%u children)", count);
  say(b);
  return true;
}

void RingHud::bind(Slot& s, std::uintptr_t panel, const std::uintptr_t (&widgets)[3]) {
  s.panel = panel;
  s.ring = widgets[0];
  s.number = Label{.widget = widgets[1]};
  s.unit = Label{.widget = widgets[2]};
  for (Label* l : {&s.number, &s.unit}) readAt(l->widget + widget::kPointSize, l->points);
  s.shown = s.painted = false;
  s.shownSpeed = -1;
  s.unseenMs = 0;
  s.paintsBefore = fns_.paintCount();
}

void RingHud::place(std::uintptr_t w, float right, float bottom) {
  const std::array<float, 4> want{0, 0, right, bottom};
  constexpr std::array<std::uint32_t, 2> kCorner{kAlignRight, kAlignRight};
  std::array<float, 4> now{};
  std::array<std::uint32_t, 2> align{};
  if (!readAt(w + widget::kMargins, now) || !readAt(w + widget::kHAlign, align)) return;
  if (now == want && align == kCorner) return;
  writeAt(w + widget::kMargins, want);
  writeAt(w + widget::kHAlign, kCorner);
  fns_.invalidateLayout(ptr(w));
}

void RingHud::setLabel(Label& l, const std::string& text, int points) {
  if (l.text != text) {
    fns_.setText(ptr(l.widget), text.c_str());
    l.text = text;
  }
  if (points == l.points) return;
  l.points = static_cast<std::int16_t>(points);
  writeAt(l.widget + widget::kPointSize, l.points);
  fns_.markDirty(ptr(l.widget), widget::kDirtyText);
  fns_.invalidateLayout(ptr(l.widget));
}

// `right`, `bottom`: where the middle of the text goes, from the frame's edges.
void RingHud::centre(const Label& l, float right, float bottom) {
  const auto size = sizeOf(l.widget);
  place(l.widget, right - size[0] / 2, bottom - size[1] / 2);
}

void RingHud::show(Slot& s, bool visible) {
  for (std::uintptr_t w : {s.ring, s.number.widget, s.unit.widget})
    fns_.setVisible(ptr(w), visible ? 1 : 0);
}

// Whether the ring really is on screen, or at least has not had a fair chance yet.
bool RingHud::working(Slot& s, std::uint64_t nowMs) {
  const std::uint64_t dt = std::min<std::uint64_t>(nowMs - s.lastMs, 100);
  s.lastMs = nowMs;
  if (s.painted) return true;
  const auto ring = sizeOf(s.ring), number = sizeOf(s.number.widget), unit = sizeOf(s.unit.widget);
  if (fns_.paintCount() != s.paintsBefore && ring[0] > 0 && number[0] > 0 && unit[0] > 0) {
    s.painted = true;
    char b[200];
    std::snprintf(b, sizeof b,
                  "ring on screen: box %.1fx%.1f, number %.1fx%.1f at %d points, unit %.1fx%.1f at "
                  "%d points",
                  ring[0], ring[1], number[0], number[1], s.number.points, unit[0], unit[1],
                  s.unit.points);
    say(b);
    return true;
  }
  std::uint8_t frameShown = 0;
  readAt(s.panel + widget::kShown, frameShown);
  if (frameShown == 1) s.unseenMs += dt;  // a hidden minimap proves nothing
  return s.unseenMs < kGiveUpMs;
}
