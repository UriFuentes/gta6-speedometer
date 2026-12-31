#pragma once
#include <cstdint>
#include <string>

#include "core/shape_path.h"
#include "phone/phone_app.h"

// The app's pictures, in the phone's own units. Each piece is one shape widget over the whole
// screen; in this order, later ones on top.
namespace app_drawing {

inline constexpr float kWidth = 864, kHeight = 1536;
inline constexpr float kIconSize = 144;

enum class Piece : std::uint8_t { background, preview, header, units, limit, simple, rate, dialog };
inline constexpr int kPieces = 8;

struct View {
  Settings settings;
  Spot spot = Spot::mph;
  bool warning = false;
  float signOut = 0;  // of the sign in the preview, 0..1

  bool operator==(const View&) const = default;
};

Drawing draw(Piece piece, const View& view);
Drawing drawIcon();

}  // namespace app_drawing
