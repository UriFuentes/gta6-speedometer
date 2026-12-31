#include "phone/app_drawing.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/gauge.h"
#include "core/limit_sign.h"
#include "phone/font.h"

namespace app_drawing {
namespace {

// Measures below are those of the draft, whose screen is 366 wide.
constexpr float kScreenW = 366, kScale = kWidth / kScreenW, kScreenH = kHeight / kScale;
constexpr float kLeft = 16, kRowW = 334, kRight = kLeft + kRowW;

constexpr std::uint32_t kPage = 0xFF0C0A0F, kCard = 0xFF221F28, kWhite = 0xFFFFFFFF;
constexpr std::uint32_t kTeal = 0xFF23E6CF, kInk = 0xFF121016, kPale = 0xFFD5D0DC;
constexpr std::uint32_t kNote = 0xFFAAA5B3, kFaded = 0xFF8F8A99, kPink = 0xFFFF5F98;

struct Box {
  float x, y, w, h, r;
  float middle() const { return y + h / 2; }
};
constexpr Box kUnits{kLeft, 260, kRowW, 62, 12}, kLimit{kLeft, 331, kRowW, 95, 12};
constexpr Box kSimple{kLeft, 435, kRowW, 66, 12}, kRate{kLeft, 510, kRowW, 95, 12};
constexpr Box kPreview{kLeft, 111, kRowW, 140, 14};
constexpr float kHeaderY = 79;

void fill(ShapePainter& p, const Box& b, std::uint32_t argb) {
  p.layer(argb);
  p.roundedRect(b.x, b.y, b.w, b.h, b.r);
}

void wholeScreen(ShapePainter& p, std::uint32_t argb) {
  p.layer(argb);
  p.move(0, 0);
  p.line(kScreenW, 0);
  p.line(kScreenW, kScreenH);
  p.line(0, kScreenH);
}

// The white line around whatever has the focus.
void outline(ShapePainter& p, const Box& b, float gap) {
  const float d = gap + 1.5f;
  p.layer(0, kWhite, 3);
  p.roundedRect(b.x - d, b.y - d, b.w + 2 * d, b.h + 2 * d, b.r + d);
}

void text(ShapePainter& p, std::u16string_view s, float x, float middle, float size, Weight w,
          std::uint32_t argb) {
  p.layer(argb);
  drawText(p, s, x, middle + size * 0.355f, size, w);
}

void centred(ShapePainter& p, std::u16string_view s, float x, float middle, float size, Weight w,
             std::uint32_t argb) {
  text(p, s, x - textWidth(s, size, w) / 2, middle, size, w, argb);
}

std::u16string number(int n) {
  const std::string s = std::to_string(n);
  return {s.begin(), s.end()};
}

std::u16string_view unitName(Units u) { return u == Units::kmh ? u"km/h" : u"mph"; }

void header(ShapePainter& p, const View& v) {
  constexpr float kBackX = 26;
  p.layer(0, kWhite, 2.4f);
  p.move(kBackX + 2.75f, kHeaderY - 6.4f);
  p.line(kBackX - 3.65f, kHeaderY);
  p.line(kBackX + 2.75f, kHeaderY + 6.4f);
  if (v.spot == Spot::back) {
    p.layer(0, kWhite, 3);
    p.circle(kBackX, kHeaderY, 19.5f);
  }
  text(p, u"Speedometer", 52, kHeaderY, 25, Weight::bold, kWhite);
}

// A corner of the minimap at 67 mph on a 70 mph road, as the settings make it.
void preview(ShapePainter& p, const View& v) {
  constexpr float kMapRight = 620, kMapBottom = 350, kZoom = kRowW / 302;
  const auto onMap = [&] {
    p.place((kRight - kMapRight * kZoom) * kScale,
            (kPreview.y + kPreview.h - kMapBottom * kZoom) * kScale, kZoom * kScale);
  };
  fill(p, kPreview, 0xFF4F6D5F);
  onMap();
  p.layer(0xFF3F6C88);
  p.move(510, 199);
  p.cubic(545, 228, 592, 238, 620, 262);
  p.line(632, 262);
  p.line(632, 199);
  p.layer(0xFFA0967F);
  p.move(310, 199);
  p.line(331, 199);
  p.line(334, 280);
  p.line(335, 356);
  p.line(310, 356);
  p.layer(0, 0xFF8F8891, 48);
  p.move(318, 228);
  p.cubic(400, 258, 440, 300, 470, 345);
  p.layer(0, 0xFF8F8891, 18);
  p.move(378, 202);
  p.cubic(430, 224, 500, 250, 620, 330);
  // There is no clipping: a border in the page's colour covers what sticks out.
  constexpr float kBorder = 40;
  p.place(0, 0, kScale);
  p.layer(0, kPage, kBorder);
  p.roundedRect(kPreview.x - kBorder / 2, kPreview.y - kBorder / 2, kPreview.w + kBorder,
                kPreview.h + kBorder, kPreview.r + kBorder / 2);

  constexpr float kMps = 67 / 2.2369363f, kLimitMps = 70 / 2.2369363f;
  const Units units = v.settings.units;
  const std::u16string speed = number(speedFromMps(kMps, units));
  onMap();
  if (v.settings.simple) {
    const std::u16string line = speed + u' ' + std::u16string(unitName(units));
    const float x = 604 - textWidth(line, 33, Weight::regular);
    p.layer(0, kInk, 5);
    drawText(p, line, x, 332, 33, Weight::regular);
    p.layer(kWhite);
    drawText(p, line, x, 332, 33, Weight::regular);
    return;
  }
  constexpr float kRingX = 553, kRingY = 283;
  p.place((kRight - (kMapRight - kRingX + gauge::kCentreX) * kZoom) * kScale,
          (kPreview.y + kPreview.h - (kMapBottom - kRingY + gauge::kCentreY) * kZoom) * kScale,
          kZoom * kScale);
  gauge::paint(p, {.mph = 67,
                   .limit = postedLimitFromMps(kLimitMps, units).value_or(0),
                   .signOut = v.signOut});
  onMap();
  centred(p, speed, kRingX, kRingY - gauge::kNumberRise, speed.size() > 2 ? 32.0f : 40.0f,
          Weight::regular, kWhite);
  centred(p, unitName(units), kRingX, kRingY + gauge::kUnitDrop, 20, Weight::regular, 0xFFE9E6EC);
}

struct Choice {
  std::u16string_view name;
  Spot spot;
  bool on;
};

// Buttons side by side, one of them on.
void choices(ShapePainter& p, const Box& all, const std::vector<Choice>& list, Spot focus,
             bool usable = true) {
  constexpr float kGap = 2;
  fill(p, all, kPage);
  const auto n = static_cast<float>(list.size());
  const float w = (all.w - kGap * (n - 1)) / n;
  Box b{all.x, all.y, w, all.h, 10};
  Box focused{};
  for (const Choice& c : list) {
    if (c.on) fill(p, b, usable ? kTeal : 0xFF35313D);
    centred(p, c.name, b.x + w / 2, b.middle(), 15, Weight::bold,
            !usable ? 0xFF77717F : c.on ? kInk : kPale);
    if (c.spot == focus) focused = b;
    b.x += w + kGap;
  }
  if (focused.w > 0) outline(p, focused, 1);
}

// A row with its name above such buttons.
void choiceRow(ShapePainter& p, const Box& row, std::u16string_view name,
               const std::vector<Choice>& list, Spot focus, bool usable = true) {
  fill(p, row, kCard);
  text(p, name, row.x + 14, row.y + 22, 16, Weight::bold, usable ? kWhite : kFaded);
  choices(p, {row.x + 9, row.y + 42, row.w - 18, 44, 10}, list, focus, usable);
}

void toggle(ShapePainter& p, const Box& row, std::u16string_view name, std::u16string_view note,
            bool on, bool focused) {
  fill(p, row, kCard);
  text(p, name, row.x + 14, row.middle() - 10, 16, Weight::bold, kWhite);
  text(p, note, row.x + 14, row.middle() + 10, 13, Weight::regular, kNote);
  const Box track{row.x + row.w - 64, row.middle() - 15, 50, 30, 15};
  fill(p, track, on ? 0xFF0F9C8D : 0xFF4D4757);
  p.layer(kWhite);
  p.circle(track.x + (on ? 35.0f : 15.0f), track.middle(), 12);
  if (focused) outline(p, row, 1);
}

std::vector<std::u16string> wrapped(std::u16string_view s, float size, Weight w, float width) {
  std::vector<std::u16string> lines(1);
  while (!s.empty()) {
    const std::size_t end = std::min(s.find(u' '), s.size());
    const std::u16string word(s.substr(0, end));
    s.remove_prefix(std::min(end + 1, s.size()));
    std::u16string longer = lines.back().empty() ? word : lines.back() + u' ' + word;
    if (!lines.back().empty() && textWidth(longer, size, w) > width)
      lines.push_back(word);
    else
      lines.back() = std::move(longer);
  }
  return lines;
}

void dialog(ShapePainter& p, const View& v) {
  constexpr float kW = 306, kX = (kScreenW - kW) / 2, kLine = 21, kMiddle = kScreenW / 2;
  const auto lines = wrapped(
      u"Instant checks your speed constantly and drains your phone’s battery faster.", 15,
      Weight::regular, kW - 36);
  const float body = kLine * static_cast<float>(lines.size());
  const float h = 193 + body, top = (kScreenH - h) / 2;
  wholeScreen(p, 0xCC08070B);
  fill(p, {kX, top, kW, h, 20}, 0xFF2B2732);
  const float bx = kMiddle - 34, by = top + 24;
  p.layer(0, kWhite, 3.5f);
  p.roundedRect(bx + 2, by + 2, 58, 32, 8);
  fill(p, {bx + 62.5f, by + 12, 5, 12, 2.4f}, kWhite);
  fill(p, {bx + 8, by + 8, 13, 20, 3}, kPink);
  centred(p, u"Battery drain", kMiddle, top + 87, 22, Weight::bold, kWhite);
  for (std::size_t i = 0; i < lines.size(); ++i)
    centred(p, lines[i], kMiddle, top + 107 + kLine * (static_cast<float>(i) + 0.5f), 15,
            Weight::regular, kPale);
  const Box keep{kX + 18, top + h - 66, 130, 48, 12};
  const Box use{keep.x + 140, keep.y, 130, 48, 12};
  fill(p, keep, kWhite);
  centred(p, v.settings.updateMs == 2000 ? u"Keep 2 s" : u"Keep 1 s", keep.x + 65, keep.middle(),
          15, Weight::bold, kInk);
  fill(p, use, 0xFF47414F);
  centred(p, u"Use Instant", use.x + 65, use.middle(), 15, Weight::bold, kWhite);
  outline(p, v.spot == Spot::use ? use : keep, 2);
}

}  // namespace

Drawing draw(Piece piece, const View& v) {
  ShapePainter p;
  p.place(0, 0, kScale);
  const Settings& s = v.settings;
  switch (piece) {
    case Piece::background: wholeScreen(p, kPage); break;
    case Piece::header: header(p, v); break;
    case Piece::preview: preview(p, v); break;
    case Piece::units:
      fill(p, kUnits, kCard);
      text(p, u"Units", kLeft + 14, kUnits.middle(), 16, Weight::bold, kWhite);
      choices(p, {kRight - 163, kUnits.y + 9, 154, 44, 10},
              {{u"mph", Spot::mph, s.units == Units::mph},
               {u"km/h", Spot::kmh, s.units == Units::kmh}},
              v.spot);
      break;
    case Piece::limit:
      choiceRow(p, kLimit, u"Speed limit visibility",
                {{u"Dynamic", Spot::limitDynamic, s.limitShow == LimitShow::dynamic},
                 {u"Always", Spot::limitAlways, s.limitShow == LimitShow::always},
                 {u"Off", Spot::limitOff, s.limitShow == LimitShow::off}},
                v.spot, !s.simple);
      if (s.simple) {
        constexpr std::u16string_view kWhy = u"Needs the ring";
        text(p, kWhy, kRight - 14 - textWidth(kWhy, 13, Weight::regular), kLimit.y + 22, 13,
             Weight::regular, kNote);
      }
      break;
    case Piece::simple:
      toggle(p, kSimple, u"Simplified speedometer", u"Just your speed, no ring", s.simple,
             v.spot == Spot::simple);
      break;
    case Piece::rate:
      choiceRow(p, kRate, u"Speed update rate",
                {{u"Instant", Spot::instant, s.updateMs == 0},
                 {u"1 s", Spot::oneSecond, s.updateMs == 1000},
                 {u"2 s", Spot::twoSeconds, s.updateMs == 2000}},
                v.spot);
      break;
    case Piece::dialog: dialog(p, v); break;
  }
  return p.finish();
}

Drawing drawIcon() {
  ShapePainter p;
  p.place(0, 0, kIconSize / 56);
  p.layer(kInk);
  p.circle(28, 28, 28.2f);
  p.layer(0, 0xFF48444F, 5);
  p.arc(28, 28, 18.5f, 18.5f, 135, 405);
  p.layer(0, kTeal, 5);
  p.arc(28, 28, 18.5f, 18.5f, 135, 315);
  p.layer(0, kPink, 4);
  p.move(28, 28);
  p.line(37, 20);
  p.layer(kWhite);
  p.circle(28, 28, 4);
  return p.finish();
}

}  // namespace app_drawing
