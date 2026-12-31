#pragma once
#include <cstdint>
#include <vector>

#include "core/shape_path.h"

// Paints the mod's vector drawings (see core/shape_path.h) into an RGBA8 frame: the phone app's
// screen and its icon. Fills by the non-zero winding rule; strokes are round-joined and round
// capped. The frame is drawn `supersample` times larger and averaged down, which is its
// antialiasing.
namespace raster {

struct Frame {
  int width = 0;
  int height = 0;
  std::vector<std::uint8_t> rgba;  // width * height * 4 bytes, straight alpha
};

struct Point {
  float x = 0, y = 0;
};

// A drawing's coordinates are twips (20 per UI unit). `scale` is pixels per twip; the drawing's
// origin lands at `originX`, `originY` pixels.
class Canvas {
 public:
  Canvas(int width, int height, float scale, float originX, float originY, int supersample = 2);

  void draw(const Drawing& drawing);

  // The averaged frame. The canvas is left empty.
  Frame resolve();

 private:
  void fill(const std::vector<std::vector<Point>>& contours, std::uint32_t argb);
  void stroke(const std::vector<Point>& poly, const Drawing::Stroke& s);
  void blend(int y, int xa, int xb, std::uint32_t argb);

  int width_ = 0, height_ = 0;     // of this canvas, pixels, supersampled
  int outWidth_ = 0, outHeight_ = 0;
  int supersample_ = 1;
  float scale_ = 0;  // pixels per twip
  float originX_ = 0, originY_ = 0;
  std::vector<std::uint8_t> px_;  // premultiplied RGBA
};

}  // namespace raster
