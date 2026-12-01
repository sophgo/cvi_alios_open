#include "utils/image_draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "utils/tdl_log.hpp"

namespace {

// Classic 5x7 bitmap font (glcdfont, public domain), ASCII 0x20..0x7E.
// Column-major: 5 bytes per glyph, bit n of a byte is row n (row 0 = top).
// Bit 7 is used by descenders (',', 'g', 'p', 'q', 'y').
const uint8_t kFont5x7[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00},
    {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x36, 0x49, 0x56, 0x20, 0x50}, {0x00, 0x08, 0x07, 0x03, 0x00},
    {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00},
    {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x80, 0x70, 0x30, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08},
    {0x00, 0x00, 0x60, 0x60, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x72, 0x49, 0x49, 0x49, 0x46}, {0x21, 0x41, 0x49, 0x4D, 0x33},
    {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 0x09, 0x07},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x46, 0x49, 0x49, 0x29, 0x1E},
    {0x00, 0x00, 0x14, 0x00, 0x00}, {0x00, 0x40, 0x34, 0x00, 0x00},
    {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14},
    {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x59, 0x09, 0x06},
    {0x3E, 0x41, 0x5D, 0x59, 0x4E}, {0x7C, 0x12, 0x11, 0x12, 0x7C},
    {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x41, 0x51, 0x73},
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x1C, 0x02, 0x7F},
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x26, 0x49, 0x49, 0x49, 0x32},
    {0x03, 0x01, 0x7F, 0x01, 0x03}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x03, 0x04, 0x78, 0x04, 0x03},
    {0x61, 0x59, 0x49, 0x4D, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x41},
    {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x41, 0x7F},
    {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},
    {0x00, 0x03, 0x07, 0x08, 0x00}, {0x20, 0x54, 0x54, 0x78, 0x40},
    {0x7F, 0x28, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x28},
    {0x38, 0x44, 0x44, 0x28, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18},
    {0x00, 0x08, 0x7E, 0x09, 0x02}, {0x18, 0xA4, 0xA4, 0x9C, 0x78},
    {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00},
    {0x20, 0x40, 0x40, 0x3D, 0x00}, {0x7F, 0x10, 0x28, 0x44, 0x00},
    {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x78, 0x04, 0x78},
    {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38},
    {0xFC, 0x18, 0x24, 0x24, 0x18}, {0x18, 0x24, 0x24, 0x18, 0xFC},
    {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x24},
    {0x04, 0x04, 0x3F, 0x44, 0x24}, {0x3C, 0x40, 0x40, 0x20, 0x7C},
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C},
    {0x44, 0x28, 0x10, 0x28, 0x44}, {0x4C, 0x90, 0x90, 0x90, 0x7C},
    {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x08, 0x36, 0x41, 0x00},
    {0x00, 0x00, 0x77, 0x00, 0x00}, {0x00, 0x41, 0x36, 0x08, 0x00},
    {0x02, 0x01, 0x02, 0x04, 0x02},
};
constexpr int kGlyphW = 5;
constexpr int kGlyphH = 8;  // 7 rows + descender row
constexpr int kGlyphAdvance = 6;

inline bool validCanvas(const DrawCanvas& c) {
  return c.data != nullptr && c.width > 0 && c.height > 0 &&
         (c.channels >= 1 && c.channels <= 3) && c.stride > 0;
}

inline void putPixelUnchecked(DrawCanvas& c, int x, int y, DrawColor col) {
  uint8_t* p = c.data + static_cast<size_t>(y) * c.stride +
               static_cast<size_t>(x) * c.channels;
  if (c.channels == 1) {
    p[0] = static_cast<uint8_t>((77 * col.r + 150 * col.g + 29 * col.b) >> 8);
  } else if (c.channels == 2) {
    p[0] = col.r;
    p[1] = col.g;
  } else if (c.is_bgr) {
    p[0] = col.b;
    p[1] = col.g;
    p[2] = col.r;
  } else {
    p[0] = col.r;
    p[1] = col.g;
    p[2] = col.b;
  }
}

// Fill the clipped rectangle [x1,x2] x [y1,y2].
void fillRect(DrawCanvas& c, int x1, int y1, int x2, int y2, DrawColor col) {
  if (x1 > x2) std::swap(x1, x2);
  if (y1 > y2) std::swap(y1, y2);
  x1 = std::max(x1, 0);
  y1 = std::max(y1, 0);
  x2 = std::min(x2, static_cast<int>(c.width) - 1);
  y2 = std::min(y2, static_cast<int>(c.height) - 1);
  for (int y = y1; y <= y2; ++y) {
    for (int x = x1; x <= x2; ++x) {
      putPixelUnchecked(c, x, y, col);
    }
  }
}

// Stamp a `t` x `t` square centred on (x, y): the brush used by line().
inline void stamp(DrawCanvas& c, int x, int y, int t, DrawColor col) {
  if (t <= 1) {
    if (x >= 0 && y >= 0 && x < static_cast<int>(c.width) &&
        y < static_cast<int>(c.height)) {
      putPixelUnchecked(c, x, y, col);
    }
    return;
  }
  const int lo = t / 2;
  const int hi = (t - 1) / 2;
  fillRect(c, x - lo, y - lo, x + hi, y + hi, col);
}

// Liang-Barsky clip of the segment (x1,y1)-(x2,y2) to the rectangle
// [xmin,xmax] x [ymin,ymax]. Returns false when nothing is inside. Works in
// double so that wildly out-of-range (uninitialised) coordinates are handled
// without overflow; the clipped endpoints are then rounded back to int.
bool clipSegment(int& x1, int& y1, int& x2, int& y2, int xmin, int ymin,
                 int xmax, int ymax) {
  double t0 = 0.0, t1 = 1.0;
  const double dx = static_cast<double>(x2) - x1;
  const double dy = static_cast<double>(y2) - y1;
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {
      static_cast<double>(x1) - xmin, static_cast<double>(xmax) - x1,
      static_cast<double>(y1) - ymin, static_cast<double>(ymax) - y1};
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0.0) {
      if (q[i] < 0.0) return false;
      continue;
    }
    const double r = q[i] / p[i];
    if (p[i] < 0.0) {
      if (r > t1) return false;
      if (r > t0) t0 = r;
    } else {
      if (r < t0) return false;
      if (r < t1) t1 = r;
    }
  }
  const double cx1 = x1 + t0 * dx, cy1 = y1 + t0 * dy;
  const double cx2 = x1 + t1 * dx, cy2 = y1 + t1 * dy;
  // floor(v + 0.5) instead of std::lround: the AliOS toolchain's C++
  // library lacks the C++11 <cmath> additions.
  x1 = static_cast<int>(std::floor(cx1 + 0.5));
  y1 = static_cast<int>(std::floor(cy1 + 0.5));
  x2 = static_cast<int>(std::floor(cx2 + 0.5));
  y2 = static_cast<int>(std::floor(cy2 + 0.5));
  return true;
}

}  // namespace

int32_t ImageDraw::canvasFromImage(const std::shared_ptr<BaseImage>& image,
                                   DrawCanvas& canvas) {
  if (image == nullptr) {
    LOGE("ImageDraw: image is nullptr");
    return -1;
  }
  const ImageFormat fmt = image->getImageFormat();
  if (fmt != ImageFormat::RGB_PACKED && fmt != ImageFormat::BGR_PACKED &&
      fmt != ImageFormat::GRAY) {
    LOGE("ImageDraw: only RGB_PACKED/BGR_PACKED/GRAY supported, got %d",
         static_cast<int>(fmt));
    return -1;
  }
  if (image->getPixDataType() != TDLDataType::UINT8) {
    LOGE("ImageDraw: only UINT8 images supported, got %d",
         static_cast<int>(image->getPixDataType()));
    return -1;
  }
  canvas.data = image->getVirtualAddress()[0];
  canvas.width = image->getWidth();
  canvas.height = image->getHeight();
  canvas.channels = (fmt == ImageFormat::GRAY) ? 1 : 3;
  canvas.stride = image->getStrides()[0];
  if (canvas.stride == 0) canvas.stride = canvas.width * canvas.channels;
  canvas.is_bgr = (fmt == ImageFormat::BGR_PACKED);
  return validCanvas(canvas) ? 0 : -1;
}

DrawCanvas ImageDraw::canvasFromBuffer(uint8_t* data, uint32_t width,
                                       uint32_t height, uint32_t channels,
                                       uint32_t stride, bool is_bgr) {
  DrawCanvas c;
  c.data = data;
  c.width = width;
  c.height = height;
  c.channels = channels;
  c.stride = stride ? stride : width * channels;
  c.is_bgr = is_bgr;
  return c;
}

void ImageDraw::setPixel(DrawCanvas& canvas, int x, int y, DrawColor color) {
  if (!validCanvas(canvas)) return;
  stamp(canvas, x, y, 1, color);
}

void ImageDraw::rectangle(DrawCanvas& c, int x1, int y1, int x2, int y2,
                          DrawColor color, int thickness) {
  if (!validCanvas(c)) return;
  if (x1 > x2) std::swap(x1, x2);
  if (y1 > y2) std::swap(y1, y2);
  if (thickness < 0) {
    fillRect(c, x1, y1, x2, y2, color);
    return;
  }
  const int t = std::max(1, thickness);
  const int lo = t / 2;                                    // grow outwards
  const int hi = (t - 1) / 2;                              // grow inwards
  fillRect(c, x1 - lo, y1 - lo, x2 + lo, y1 + hi, color);  // top
  fillRect(c, x1 - lo, y2 - hi, x2 + lo, y2 + lo, color);  // bottom
  fillRect(c, x1 - lo, y1 - lo, x1 + hi, y2 + lo, color);  // left
  fillRect(c, x2 - hi, y1 - lo, x2 + lo, y2 + lo, color);  // right
}

void ImageDraw::line(DrawCanvas& c, int x1, int y1, int x2, int y2,
                     DrawColor color, int thickness) {
  if (!validCanvas(c)) return;
  const int t = std::max(1, thickness);
  // Clip to the canvas expanded by the brush size first (like cv::clipLine),
  // so the raster loop below never runs more than ~width+height steps even
  // for garbage / uninitialised coordinates.
  const int margin = t;
  if (!clipSegment(x1, y1, x2, y2, -margin, -margin,
                   static_cast<int>(c.width) - 1 + margin,
                   static_cast<int>(c.height) - 1 + margin)) {
    return;
  }
  int dx = std::abs(x2 - x1), dy = -std::abs(y2 - y1);
  int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
  int err = dx + dy;
  int x = x1, y = y1;
  long remaining = static_cast<long>(dx) - dy + 1;
  while (remaining-- > 0) {
    stamp(c, x, y, t, color);
    if (x == x2 && y == y2) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y += sy;
    }
  }
}

void ImageDraw::circle(DrawCanvas& c, int cx, int cy, int radius,
                       DrawColor color, int thickness) {
  if (!validCanvas(c) || radius < 0) return;
  int r_out, r_in;
  if (thickness < 0) {
    r_out = radius;
    r_in = -1;
  } else {
    const int t = std::max(1, thickness);
    r_out = radius + t / 2;
    r_in = radius - (t + 1) / 2;  // may be negative -> filled
  }
  const int x_lo = std::max(cx - r_out, 0);
  const int x_hi = std::min(cx + r_out, static_cast<int>(c.width) - 1);
  const int y_lo = std::max(cy - r_out, 0);
  const int y_hi = std::min(cy + r_out, static_cast<int>(c.height) - 1);
  const long out2 = static_cast<long>(r_out) * r_out + r_out;  // +r: round
  const long in2 = r_in < 0 ? -1 : static_cast<long>(r_in) * r_in + r_in;
  for (int y = y_lo; y <= y_hi; ++y) {
    const long dy = y - cy;
    for (int x = x_lo; x <= x_hi; ++x) {
      const long dx = x - cx;
      const long d2 = dx * dx + dy * dy;
      if (d2 <= out2 && d2 > in2) putPixelUnchecked(c, x, y, color);
    }
  }
}

void ImageDraw::polylines(DrawCanvas& c,
                          const std::vector<std::pair<int, int>>& points,
                          bool closed, DrawColor color, int thickness) {
  if (!validCanvas(c) || points.size() < 2) return;
  for (size_t i = 1; i < points.size(); ++i) {
    line(c, points[i - 1].first, points[i - 1].second, points[i].first,
         points[i].second, color, thickness);
  }
  if (closed) {
    line(c, points.back().first, points.back().second, points.front().first,
         points.front().second, color, thickness);
  }
}

int ImageDraw::textWidth(const std::string& str, int scale) {
  if (str.empty()) return 0;
  scale = std::max(1, scale);
  return static_cast<int>(str.size()) * kGlyphAdvance * scale - scale;
}

int ImageDraw::textHeight(int scale) { return 7 * std::max(1, scale); }

void ImageDraw::text(DrawCanvas& c, int x, int y, const std::string& str,
                     DrawColor color, int scale) {
  if (!validCanvas(c)) return;
  scale = std::max(1, scale);
  // (x, y) is the baseline: glyph row 6 sits on it, descender row 7 below.
  const int top = y - 7 * scale + 1;
  int pen_x = x;
  for (unsigned char ch : str) {
    int idx = (ch >= 0x20 && ch <= 0x7E) ? ch - 0x20 : '?' - 0x20;
    const uint8_t* glyph = kFont5x7[idx];
    for (int col = 0; col < kGlyphW; ++col) {
      const uint8_t bits = glyph[col];
      for (int row = 0; row < kGlyphH; ++row) {
        if (bits & (1u << row)) {
          fillRect(c, pen_x + col * scale, top + row * scale,
                   pen_x + col * scale + scale - 1,
                   top + row * scale + scale - 1, color);
        }
      }
    }
    pen_x += kGlyphAdvance * scale;
  }
}

// ---- BaseImage overloads ----

int32_t ImageDraw::rectangle(const std::shared_ptr<BaseImage>& image, int x1,
                             int y1, int x2, int y2, DrawColor color,
                             int thickness) {
  DrawCanvas c;
  if (canvasFromImage(image, c) != 0) return -1;
  rectangle(c, x1, y1, x2, y2, color, thickness);
  return 0;
}

int32_t ImageDraw::line(const std::shared_ptr<BaseImage>& image, int x1, int y1,
                        int x2, int y2, DrawColor color, int thickness) {
  DrawCanvas c;
  if (canvasFromImage(image, c) != 0) return -1;
  line(c, x1, y1, x2, y2, color, thickness);
  return 0;
}

int32_t ImageDraw::circle(const std::shared_ptr<BaseImage>& image, int cx,
                          int cy, int radius, DrawColor color, int thickness) {
  DrawCanvas c;
  if (canvasFromImage(image, c) != 0) return -1;
  circle(c, cx, cy, radius, color, thickness);
  return 0;
}

int32_t ImageDraw::polylines(const std::shared_ptr<BaseImage>& image,
                             const std::vector<std::pair<int, int>>& points,
                             bool closed, DrawColor color, int thickness) {
  DrawCanvas c;
  if (canvasFromImage(image, c) != 0) return -1;
  polylines(c, points, closed, color, thickness);
  return 0;
}

int32_t ImageDraw::text(const std::shared_ptr<BaseImage>& image, int x, int y,
                        const std::string& str, DrawColor color, int scale) {
  DrawCanvas c;
  if (canvasFromImage(image, c) != 0) return -1;
  text(c, x, y, str, color, scale);
  return 0;
}
