#ifndef TDL_IMAGE_DRAW_HPP
#define TDL_IMAGE_DRAW_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "image/base_image.hpp"

// Minimal CPU drawing helpers for 8-bit packed images (RGB / BGR / GRAY).
// They replace the cv::rectangle / cv::line / cv::circle / cv::putText calls
// that used to live in the samples, so no OpenCV is needed for visualisation.
//
// Colors are always given as RGB; the canvas knows whether the pixel order in
// memory is BGR and swaps accordingly. On a GRAY canvas the luma of the color
// is used (so DrawColor{v, v, v} writes exactly v). A 2-channel canvas is a
// raw interleaved plane (e.g. the UV plane of NV12/NV21): byte 0 gets `r`,
// byte 1 gets `g`.

struct DrawColor {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

// A non-owning view onto a packed 8-bit image buffer.
struct DrawCanvas {
  uint8_t* data = nullptr;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t stride = 0;    // bytes per row
  uint32_t channels = 0;  // 1, 2 or 3
  bool is_bgr = false;    // only meaningful when channels == 3
};

class ImageDraw {
 public:
  // Build a canvas view on an image. Only UINT8 RGB_PACKED / BGR_PACKED /
  // GRAY images are supported. The caller keeps the image alive while
  // drawing; call image->flushCache() afterwards if hardware will read it.
  static int32_t canvasFromImage(const std::shared_ptr<BaseImage>& image,
                                 DrawCanvas& canvas);

  // Build a canvas view on a raw packed buffer (stride 0 = width*channels).
  static DrawCanvas canvasFromBuffer(uint8_t* data, uint32_t width,
                                     uint32_t height, uint32_t channels,
                                     uint32_t stride = 0, bool is_bgr = false);

  static void setPixel(DrawCanvas& canvas, int x, int y, DrawColor color);

  // Axis-aligned rectangle from (x1,y1) to (x2,y2) inclusive. thickness < 0
  // fills the rectangle, otherwise the border is `thickness` pixels wide and
  // centred on the edge like cv::rectangle.
  static void rectangle(DrawCanvas& canvas, int x1, int y1, int x2, int y2,
                        DrawColor color, int thickness = 1);

  // Line segment; thickness in pixels (>= 1).
  static void line(DrawCanvas& canvas, int x1, int y1, int x2, int y2,
                   DrawColor color, int thickness = 1);

  // Circle centred at (cx, cy). thickness < 0 fills the disc.
  static void circle(DrawCanvas& canvas, int cx, int cy, int radius,
                     DrawColor color, int thickness = 1);

  // Poly-line through `points`; `closed` joins the last point to the first.
  static void polylines(DrawCanvas& canvas,
                        const std::vector<std::pair<int, int>>& points,
                        bool closed, DrawColor color, int thickness = 1);

  // Draw ASCII text with a built-in 5x7 bitmap font. (x, y) is the left end
  // of the baseline, like cv::putText. `scale` is an integer pixel multiplier
  // (1 -> 5x7 glyphs, 2 -> 10x14, ...). Non-ASCII bytes are drawn as '?'.
  static void text(DrawCanvas& canvas, int x, int y, const std::string& str,
                   DrawColor color, int scale = 1);

  // Width / height in pixels that text() will occupy for `str` at `scale`.
  static int textWidth(const std::string& str, int scale = 1);
  static int textHeight(int scale = 1);

  // ---- Convenience overloads operating directly on a BaseImage ----
  static int32_t rectangle(const std::shared_ptr<BaseImage>& image, int x1,
                           int y1, int x2, int y2, DrawColor color,
                           int thickness = 1);
  static int32_t line(const std::shared_ptr<BaseImage>& image, int x1, int y1,
                      int x2, int y2, DrawColor color, int thickness = 1);
  static int32_t circle(const std::shared_ptr<BaseImage>& image, int cx, int cy,
                        int radius, DrawColor color, int thickness = 1);
  static int32_t polylines(const std::shared_ptr<BaseImage>& image,
                           const std::vector<std::pair<int, int>>& points,
                           bool closed, DrawColor color, int thickness = 1);
  static int32_t text(const std::shared_ptr<BaseImage>& image, int x, int y,
                      const std::string& str, DrawColor color, int scale = 1);
};

namespace DrawColors {
constexpr DrawColor kRed{255, 0, 0};
constexpr DrawColor kGreen{0, 255, 0};
constexpr DrawColor kBlue{0, 0, 255};
constexpr DrawColor kYellow{255, 255, 0};
constexpr DrawColor kWhite{255, 255, 255};
constexpr DrawColor kBlack{0, 0, 0};
}  // namespace DrawColors

#endif  // TDL_IMAGE_DRAW_HPP
