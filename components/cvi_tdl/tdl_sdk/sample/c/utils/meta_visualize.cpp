#include "meta_visualize.h"
#include <math.h>
#include <stdio.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include "image/base_image.hpp"
#include "tdl_type_internal.hpp"
#include "utils/image_draw.hpp"
#include "utils/tdl_log.hpp"

#define min(x, y) (((x) <= (y)) ? (x) : (y))
#define max(x, y) (((x) >= (y)) ? (x) : (y))

namespace {

// C samples pass colors as {B, G, R} triplets (OpenCV order).
inline DrawColor colorFromBGR(const int *c) {
  return DrawColor{static_cast<uint8_t>(c[2]), static_cast<uint8_t>(c[1]),
                   static_cast<uint8_t>(c[0])};
}

// An image file decoded to packed RGB that can be drawn on and written back.
struct FileCanvas {
  std::vector<uint8_t> pixels;
  uint32_t width = 0;
  uint32_t height = 0;
  DrawCanvas canvas;

  bool load(const char *path) {
    if (ImageFactory::readImageToBuffer(path, 3, pixels, width, height) != 0) {
      LOGE("failed to read image %s\n", path);
      return false;
    }
    canvas = ImageDraw::canvasFromBuffer(pixels.data(), width, height, 3);
    return true;
  }
  int32_t save(const char *path) {
    return ImageFactory::writeImageFromBuffer(path, width, height, 3,
                                              pixels.data(), 0, false);
  }
};

inline int32_t canvasOfHandle(TDLImage image_handle, DrawCanvas &canvas) {
  TDLImageContext *image_context = (TDLImageContext *)image_handle;
  if (image_context == nullptr || image_context->image == nullptr) {
    LOGE("image handle is null\n");
    return -1;
  }
  return ImageDraw::canvasFromImage(image_context->image, canvas);
}

inline int32_t writeHandle(TDLImage image_handle, const char *output_path) {
  TDLImageContext *image_context = (TDLImageContext *)image_handle;
  return ImageFactory::writeImage(output_path, image_context->image);
}

constexpr int kTextScale = 2;  // 10x14 px glyphs, close to putText 0.5~0.6

}  // namespace

int32_t VisualizeRectangleFromFile(box_t *box, int32_t num, char *input_path,
                                   char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  for (int32_t i = 0; i < num; i++) {
    ImageDraw::rectangle(fc.canvas, int32_t(box[i].x1), int32_t(box[i].y1),
                         int32_t(box[i].x2), int32_t(box[i].y2),
                         DrawColors::kRed, 2);
  }
  return fc.save(output_path);
}

int32_t VisualizeRectangle(box_t *box, int32_t num, TDLImage image_handle,
                           char *output_path, int *colors) {
  int32_t ret = DrawRectangle(box, num, image_handle, colors);
  if (ret != 0) {
    return ret;
  }
  return writeHandle(image_handle, output_path);
}

int32_t DrawRectangle(box_t *box, int32_t num, TDLImage image_handle,
                      int *colors) {
  DrawCanvas canvas;
  if (canvasOfHandle(image_handle, canvas) != 0) {
    return -1;
  }
  for (int32_t i = 0; i < num; i++) {
    ImageDraw::rectangle(canvas, int32_t(box[i].x1), int32_t(box[i].y1),
                         int32_t(box[i].x2), int32_t(box[i].y2),
                         colorFromBGR(colors + i * 3), 2);
  }
  return 0;
}

int32_t DrawText(TDLImage image_handle, int32_t x, int32_t y, const char *text,
                 int *colors) {
  DrawCanvas canvas;
  if (canvasOfHandle(image_handle, canvas) != 0) {
    return -1;
  }
  ImageDraw::text(canvas, x, y, text, colorFromBGR(colors), kTextScale);
  return 0;
}

int32_t VisualizePointFromFile(point_t *point, int32_t num, char *input_path,
                               char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  for (int32_t i = 0; i < num; i++) {
    ImageDraw::circle(fc.canvas, int32_t(point[i].x), int32_t(point[i].y), 7,
                      DrawColors::kRed, -1);
  }
  return fc.save(output_path);
}

int32_t VisualizePoint(point_t *point, int32_t num, TDLImage image_handle,
                       char *output_path) {
  DrawCanvas canvas;
  if (canvasOfHandle(image_handle, canvas) != 0) {
    return -1;
  }
  for (int32_t i = 0; i < num; i++) {
    ImageDraw::circle(canvas, int32_t(point[i].x), int32_t(point[i].y), 7,
                      DrawColors::kRed, -1);
  }
  return writeHandle(image_handle, output_path);
}

int32_t VisualizeLine(box_t *box, int32_t num, char *input_path,
                      char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  for (int32_t i = 0; i < num; i++) {
    ImageDraw::line(fc.canvas, int32_t(box[i].x1), int32_t(box[i].y1),
                    int32_t(box[i].x2), int32_t(box[i].y2), DrawColors::kRed,
                    2);
  }
  return fc.save(output_path);
}

int32_t VisualizePolylines(point_t *point, int32_t num, char *input_path,
                           char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  std::vector<std::pair<int, int>> points;
  for (int32_t i = 0; i < num; i++) {
    points.emplace_back(static_cast<int32_t>(point[i].x),
                        static_cast<int32_t>(point[i].y));
  }
  ImageDraw::polylines(fc.canvas, points, true, DrawColors::kGreen, 2);
  return fc.save(output_path);
}

int32_t CropImage(int x, int y, int weight, int height, char *input_path,
                  char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  if (x < 0 || y < 0 || weight <= 0 || height <= 0 ||
      x + weight > (int)fc.width || y + height > (int)fc.height) {
    LOGE("The cropping area exceeds the original image range");
    return -1;
  }
  std::vector<uint8_t> cropped(static_cast<size_t>(weight) * height * 3);
  for (int r = 0; r < height; r++) {
    memcpy(cropped.data() + static_cast<size_t>(r) * weight * 3,
           fc.pixels.data() + (static_cast<size_t>(y + r) * fc.width + x) * 3,
           static_cast<size_t>(weight) * 3);
  }
  return ImageFactory::writeImageFromBuffer(output_path, weight, height, 3,
                                            cropped.data(), 0, false);
}

static DrawColor getColor(int value) {
  switch (value) {
    case 1:
      return DrawColors::kBlue;
    case 2:
      return DrawColors::kRed;
    case 3:
      return DrawColors::kGreen;
    case 4:
      return DrawColors::kYellow;
    default:
      return DrawColors::kBlack;
  }
}

int32_t MatToImage(int **mat, int weight, int height, char *output_path,
                   int scale) {
  // Keeps the historical layout: `weight` rows and `height` columns of cells.
  const uint32_t img_w = static_cast<uint32_t>(height) * scale;
  const uint32_t img_h = static_cast<uint32_t>(weight) * scale;
  std::vector<uint8_t> pixels(static_cast<size_t>(img_w) * img_h * 3, 0);
  DrawCanvas canvas =
      ImageDraw::canvasFromBuffer(pixels.data(), img_w, img_h, 3);
  for (int i = 0; i < weight; i++) {
    for (int j = 0; j < height; j++) {
      ImageDraw::rectangle(canvas, j * scale, i * scale, j * scale + scale - 1,
                           i * scale + scale - 1, getColor(mat[i][j]), -1);
    }
  }
  return ImageFactory::writeImageFromBuffer(output_path, img_w, img_h, 3,
                                            pixels.data(), 0, false);
}

int32_t VisualizTextFromFile(int32_t x, int32_t y, char *text, char *input_path,
                             char *output_path) {
  FileCanvas fc;
  if (!fc.load(input_path)) {
    return -1;
  }
  ImageDraw::text(fc.canvas, x, y, text, DrawColors::kGreen, 3);
  return fc.save(output_path);
}

int32_t VisualizText(int32_t x, int32_t y, TDLImage image_handle,
                     const char *text, char *output_path, int *colors) {
  int32_t ret = DrawText(image_handle, x, y, text, colors);
  if (ret != 0) {
    return ret;
  }
  return writeHandle(image_handle, output_path);
}

int32_t VisualizeDepthMap(TDLDepthLogits *depth_logits,
                          const char *output_path) {
  int width = depth_logits->w;
  int height = depth_logits->h;
  float *logits = depth_logits->logits;

  if (!logits) {
    LOGE("Depth logits is NULL\n");
    return -1;
  }

  const size_t n = static_cast<size_t>(width) * height;
  float min_val = logits[0];
  float max_val = logits[0];
  for (size_t i = 1; i < n; i++) {
    if (logits[i] < min_val) min_val = logits[i];
    if (logits[i] > max_val) max_val = logits[i];
  }
  const float range = max_val - min_val;
  std::vector<uint8_t> gray(n);
  for (size_t i = 0; i < n; i++) {
    float v = range > 0 ? (logits[i] - min_val) * 255.0f / range : 0.0f;
    gray[i] = static_cast<uint8_t>(v + 0.5f);
  }
  return ImageFactory::writeImageFromBuffer(output_path, width, height, 1,
                                            gray.data(), 0, false);
}

#if defined(__CV181X__) || defined(__CV180X__) || defined(__CV182X__) || \
    defined(__CV183X__) || defined(__CV184X__) || defined(__CV186X__) || \
    defined(__CV190X__)
typedef enum {
  FORMAT_YUV_420P,
  FORMAT_NV21,
} PixelFormat;

enum { PLANE_Y = 0, PLANE_U, PLANE_V, PLANE_NUM };

static float GetYuvColor(int chanel, color_rgb *color) {
  if (color == NULL) {
    return 0;
  }

  float yuv_color = 0;
  if (chanel == PLANE_Y) {
    yuv_color =
        (0.257 * color->r) + (0.504 * color->g) + (0.098 * color->b) + 16;
  } else if (chanel == PLANE_U) {
    yuv_color =
        -(.148 * color->r) - (.291 * color->g) + (.439 * color->b) + 128;
  } else if (chanel == PLANE_V) {
    yuv_color =
        (0.439 * color->r) - (0.368 * color->g) - (0.071 * color->b) + 128;
  }

  return (yuv_color < 0) ? 0 : ((yuv_color > 255.) ? 255 : yuv_color);
}

// TODO: Need refactor
int _WriteText(VIDEO_FRAME_INFO_S *frame, int x, int y, const char *name,
               color_rgb color, int thickness) {
  if (frame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV12 &&
      frame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV21 &&
      frame->stVFrame.enPixelFormat != PIXEL_FORMAT_YUV_PLANAR_420) {
    LOGE(
        "Only PIXEL_FORMAT_NV21 and PIXEL_FORMAT_YUV_PLANAR_420 are supported "
        "in DrawPolygon\n");
    return -1;
  }
  std::string name_str = name;
  int width = frame->stVFrame.u32Width;
  int height = frame->stVFrame.u32Height;
  x = max(min(x, width - 1), 0);
  y = max(min(y, height - 1), 0);

  char color_y = GetYuvColor(PLANE_Y, &color);
  char color_u = GetYuvColor(PLANE_U, &color);
  char color_v = GetYuvColor(PLANE_V, &color);

  size_t image_size = frame->stVFrame.u32Length[0] +
                      frame->stVFrame.u32Length[1] +
                      frame->stVFrame.u32Length[2];
  bool do_unmap = false;
  for (int i = 0; i < 3; ++i) {
    CVI_U32 u32DataLen =
        frame->stVFrame.u32Stride[i] * frame->stVFrame.u32Height;
    if (u32DataLen == 0) {
      continue;
    }

    frame->stVFrame.pu8VirAddr[i] = (uint8_t *)CVI_SYS_Mmap(
        frame->stVFrame.u64PhyAddr[i], frame->stVFrame.u32Length[i]);

    CVI_SYS_IonFlushCache(frame->stVFrame.u64PhyAddr[i],
                          frame->stVFrame.pu8VirAddr[i],
                          frame->stVFrame.u32Length[i]);
    do_unmap = true;
  }

  if (frame->stVFrame.enPixelFormat == PIXEL_FORMAT_YUV_PLANAR_420) {
    // 0: Y-plane, 1: U-plane, 2: V-plane
    for (int i = PLANE_Y; i < PLANE_NUM; i++) {
      char draw_color;
      if (i == PLANE_Y) {
        draw_color = color_y;
      } else if (i == PLANE_U) {
        draw_color = color_u;
      } else {
        draw_color = color_v;
      }

      int text_scale = max(thickness, 1);
      int px = x, py = y - 2;
      uint32_t plane_w = frame->stVFrame.u32Width;
      uint32_t plane_h = frame->stVFrame.u32Height;
      if (i != 0) {
        plane_w /= 2;
        plane_h /= 2;
        px /= 2;
        py /= 2;
        text_scale = max(text_scale / 2, 1);
      }
      // FIXME: Color incorrect.
      DrawCanvas plane =
          ImageDraw::canvasFromBuffer(frame->stVFrame.pu8VirAddr[i], plane_w,
                                      plane_h, 1, frame->stVFrame.u32Stride[i]);
      uint8_t v = static_cast<uint8_t>(draw_color);
      ImageDraw::text(plane, px, py, name_str, DrawColor{v, v, v}, text_scale);
    }
  } else { /* PIXEL_FORMAT_NV21 */
    // 0: Y-plane, 1: VU-plane
    for (int i = 0; i < 2; i++) {
      int text_scale = max(thickness, 1);
      int px = x, py = y - 2;
      uint32_t plane_w = frame->stVFrame.u32Width;
      uint32_t plane_h = frame->stVFrame.u32Height;
      if (i != 0) {
        plane_w /= 2;
        plane_h /= 2;
        px /= 2;
        py /= 2;
        text_scale = max(text_scale / 2, 1);
      }

      if (i == 0) {
        DrawCanvas plane = ImageDraw::canvasFromBuffer(
            frame->stVFrame.pu8VirAddr[i], plane_w, plane_h, 1,
            frame->stVFrame.u32Stride[i]);
        uint8_t v = static_cast<uint8_t>(color_y);
        ImageDraw::text(plane, px, py, name_str, DrawColor{v, v, v},
                        text_scale);
      } else {
        DrawCanvas plane = ImageDraw::canvasFromBuffer(
            frame->stVFrame.pu8VirAddr[i], plane_w, plane_h, 2,
            frame->stVFrame.u32Stride[i]);
        ImageDraw::text(plane, px, py, name_str,
                        DrawColor{static_cast<uint8_t>(color_v),
                                  static_cast<uint8_t>(color_u), 0},
                        text_scale);
      }
    }
  }
  if (do_unmap) {
    for (int i = 0; i < 3; i++) {
      CVI_U32 u32DataLen =
          frame->stVFrame.u32Stride[i] * frame->stVFrame.u32Height;
      if (u32DataLen == 0) {
        continue;
      }
      CVI_SYS_Munmap((void *)frame->stVFrame.pu8VirAddr[i],
                     frame->stVFrame.u32Length[i]);
    }
    frame->stVFrame.pu8VirAddr[0] = NULL;
    frame->stVFrame.pu8VirAddr[1] = NULL;
    frame->stVFrame.pu8VirAddr[2] = NULL;
  }

  return 0;
}

template <PixelFormat format>
void DrawRect(VIDEO_FRAME_INFO_S *frame, float x1, float x2, float y1, float y2,
              const char *name, color_rgb color, int rect_thickness,
              const bool draw_text);

template <>
void DrawRect<FORMAT_YUV_420P>(VIDEO_FRAME_INFO_S *frame, float x1, float x2,
                               float y1, float y2, const char *name,
                               color_rgb color, int rect_thickness,
                               const bool draw_text) {
  std::string name_str = name;
  int width = frame->stVFrame.u32Width;
  int height = frame->stVFrame.u32Height;
  x1 = max(min(x1, width - 1), 0);
  x2 = max(min(x2, width - 1), 0);
  y1 = max(min(y1, height - 1), 0);
  y2 = max(min(y2, height - 1), 0);

  uint8_t color_y = GetYuvColor(PLANE_Y, &color);
  uint8_t color_u = GetYuvColor(PLANE_U, &color);
  uint8_t color_v = GetYuvColor(PLANE_V, &color);

  for (int i = PLANE_Y; i < PLANE_NUM; i++) {
    int stride = frame->stVFrame.u32Stride[i];

    int draw_x1 = ((int)x1 >> 2) << 2;
    int draw_x2 = ((int)x2 >> 2) << 2;
    int draw_y1 = ((int)y1 >> 2) << 2;
    int draw_y2 = ((int)y2 >> 2) << 2;
    int draw_rect_thickness = rect_thickness;
    uint8_t draw_color;
    if (i == PLANE_Y) {
      draw_color = color_y;
    } else if (i == PLANE_U) {
      draw_color = color_u;
    } else {
      draw_color = color_v;
    }

    if (i > PLANE_Y) {
      // uv plane has half size
      draw_x1 /= 2;
      draw_x2 /= 2;
      draw_y1 /= 2;
      draw_y2 /= 2;
      draw_rect_thickness /= 2;
    }

    // draw rect vertical line
    for (int h = draw_y1; h < draw_y2; ++h) {
      for (int w = draw_x1; w < draw_x1 + draw_rect_thickness; ++w) {
        memset((void *)(frame->stVFrame.pu8VirAddr[i] + h * stride + w),
               draw_color, sizeof(draw_color));
      }
      for (int w = draw_x2 - draw_rect_thickness; (w < draw_x2) && (w >= 0);
           ++w) {
        memset((void *)(frame->stVFrame.pu8VirAddr[i] + h * stride + w),
               draw_color, sizeof(draw_color));
      }
    }

    // draw rect horizontal line
    for (int w = draw_x1; w < draw_x2; ++w) {
      for (int h = draw_y1; h < draw_y1 + draw_rect_thickness; ++h) {
        memset((void *)(frame->stVFrame.pu8VirAddr[i] + h * stride + w),
               draw_color, sizeof(draw_color));
      }
      for (int h = draw_y2 - draw_rect_thickness; (h < draw_y2) && (h >= 0);
           ++h) {
        memset((void *)(frame->stVFrame.pu8VirAddr[i] + h * stride + w),
               draw_color, sizeof(draw_color));
      }
    }

    if (!draw_text) {
      continue;
    }

    int text_scale = 2;
    int px = (int)x1, py = (int)y1 - 2;
    uint32_t plane_w = frame->stVFrame.u32Width;
    uint32_t plane_h = frame->stVFrame.u32Height;
    if (i != 0) {
      plane_w /= 2;
      plane_h /= 2;
      px /= 2;
      py /= 2;
      text_scale = 1;
    }

    DrawCanvas plane =
        ImageDraw::canvasFromBuffer(frame->stVFrame.pu8VirAddr[i], plane_w,
                                    plane_h, 1, frame->stVFrame.u32Stride[i]);
    ImageDraw::text(plane, px, py, name_str,
                    DrawColor{draw_color, draw_color, draw_color}, text_scale);
  }
}

template <>
void DrawRect<FORMAT_NV21>(VIDEO_FRAME_INFO_S *frame, float x1, float x2,
                           float y1, float y2, const char *name,
                           color_rgb color, int rect_thickness,
                           const bool draw_text) {
  std::string name_str = name;
  int width = frame->stVFrame.u32Width;
  int height = frame->stVFrame.u32Height;
  x1 = max(min(x1, width - 1), 0);
  x2 = max(min(x2, width - 1), 0);
  y1 = max(min(y1, height - 1), 0);
  y2 = max(min(y2, height - 1), 0);
  uint8_t color_y = GetYuvColor(PLANE_Y, &color);
  uint8_t color_u = GetYuvColor(PLANE_U, &color);
  uint8_t color_v = GetYuvColor(PLANE_V, &color);
  // 0: Y-plane, 1: VU-plane
  for (int i = 0; i < 2; i++) {
    int stride = frame->stVFrame.u32Stride[i];
    int draw_x1 = ((int)x1 >> 2) << 2;
    int draw_x2 = ((int)x2 >> 2) << 2;
    int draw_y1 = ((int)y1 >> 2) << 2;
    int draw_y2 = ((int)y2 >> 2) << 2;
    int draw_thickness_width = rect_thickness;
    int color = 0;
    if (i == 0) {
      color = color_y;
    } else {
      color = ((uint16_t)color_u << 8) | color_v;
    }

    if (i > 0) {
      // vu plane has half size
      draw_x1 /= 2;
      draw_x2 /= 2;
      draw_y1 /= 2;
      draw_y2 /= 2;
      draw_thickness_width /= 2;
    }
    // draw rect vertical line
    for (int h = draw_y1; h < draw_y2; ++h) {
      if (i > 0) {
        int offset = h * stride + draw_x1 * 2;
        if (uint32_t(offset + draw_thickness_width * 2) >=
            frame->stVFrame.u32Length[i]) {
          LOGE("draw_rect overflow\n");
          break;
        }
        if (draw_x1 * 2 + draw_thickness_width * 2 >= stride) {
          int overflow = (draw_x1 * 2 + draw_thickness_width * 2) - stride + 2;
          offset = max(offset - overflow, 0);
        }
        std::fill_n((uint16_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    draw_thickness_width, (uint16_t)color);
        // this would not be overflowed
        offset = h * stride + (draw_x2 - draw_thickness_width) * 2;
        std::fill_n((uint16_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    draw_thickness_width, (uint16_t)color);
      } else {
        int offset = h * stride + draw_x1;
        std::fill_n((uint8_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    draw_thickness_width, (uint8_t)color);
        offset = h * stride + (draw_x2 - draw_thickness_width);
        std::fill_n((uint8_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    draw_thickness_width, (uint8_t)color);
      }
    }
    // draw rect horizontal line
    int hstart = draw_y1;
    if (hstart + draw_thickness_width >= height) {
      hstart = height - draw_thickness_width;
    }
    for (int h = hstart; h < hstart + draw_thickness_width; ++h) {
      if (i > 0) {
        int offset = h * stride + draw_x1 * 2;
        int box_width = ((draw_x2 - draw_thickness_width) - draw_x1);
        if (box_width < 0) {
          box_width = 0;
        }
        std::fill_n((uint16_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    box_width, (uint16_t)color);
      } else {
        int offset = h * stride + draw_x1;
        int box_width = ((draw_x2 - draw_thickness_width) - draw_x1);
        if (box_width < 0) {
          box_width = 0;
        }
        std::fill_n((uint8_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    box_width, (uint8_t)color);
      }
    }

    for (int h = draw_y2 - draw_thickness_width; (h < draw_y2) && (h >= 0);
         ++h) {
      if (i > 0) {
        int offset = h * stride + draw_x1 * 2;
        int box_width = ((draw_x2 - draw_thickness_width) - draw_x1);
        if (box_width < 0) {
          box_width = 0;
        }
        std::fill_n((uint16_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    box_width, (uint16_t)color);
      } else {
        int offset = h * stride + draw_x1;
        int box_width = ((draw_x2 - draw_thickness_width) - draw_x1);
        if (box_width < 0) {
          box_width = 0;
        }
        std::fill_n((uint8_t *)(frame->stVFrame.pu8VirAddr[i] + offset),
                    box_width, (uint8_t)color);
      }
    }

    if (!draw_text) {
      continue;
    }

    int text_scale = 3;
    int px = (int)x1, py = (int)y1 - 2;
    uint32_t plane_w = frame->stVFrame.u32Width;
    uint32_t plane_h = frame->stVFrame.u32Height;
    if (i != 0) {
      plane_w /= 2;
      plane_h /= 2;
      px /= 2;
      py /= 2;
      text_scale = 1;
    }

    if (i == 0) {
      DrawCanvas plane =
          ImageDraw::canvasFromBuffer(frame->stVFrame.pu8VirAddr[i], plane_w,
                                      plane_h, 1, frame->stVFrame.u32Stride[i]);
      uint8_t v = static_cast<uint8_t>(color);
      ImageDraw::text(plane, px, py, name_str, DrawColor{v, v, v}, text_scale);
    } else {
      DrawCanvas plane =
          ImageDraw::canvasFromBuffer(frame->stVFrame.pu8VirAddr[i], plane_w,
                                      plane_h, 2, frame->stVFrame.u32Stride[i]);
      ImageDraw::text(plane, px, py, name_str,
                      DrawColor{static_cast<uint8_t>(color_v),
                                static_cast<uint8_t>(color_u), 0},
                      text_scale);
    }
  }
}

int WriteText(char *name, int x, int y, VIDEO_FRAME_INFO_S *drawFrame,
              TDLBrush brush) {
  color_rgb rgb_color = brush.color;
  if (rgb_color.r == -1) rgb_color.r = DEFAULT_RECT_COLOR_R;
  if (rgb_color.g == -1) rgb_color.g = DEFAULT_RECT_COLOR_G;
  if (rgb_color.b == -1) rgb_color.b = DEFAULT_RECT_COLOR_B;

  return _WriteText(drawFrame, x, y, name, rgb_color, brush.size);
}

template <typename MetaType>
int DrawMeta(const MetaType *meta, VIDEO_FRAME_INFO_S *drawFrame,
             const bool drawText, const std::vector<TDLBrush> &brushes) {
  if (drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV21 &&
      drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV12 &&
      drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_YUV_PLANAR_420) {
    LOGE(
        "Only PIXEL_FORMAT_NV21 and PIXEL_FORMAT_YUV_PLANAR_420 are supported "
        "in DrawMeta\n");
    return -1;
  }

  if (meta->size == 0) {
    return 0;
  }

  size_t image_size = drawFrame->stVFrame.u32Length[0] +
                      drawFrame->stVFrame.u32Length[1] +
                      drawFrame->stVFrame.u32Length[2];

  bool do_unmap = false;
  for (int i = 0; i < 3; ++i) {
    CVI_U32 u32DataLen =
        drawFrame->stVFrame.u32Stride[i] * drawFrame->stVFrame.u32Height;
    if (u32DataLen == 0) {
      continue;
    }

    drawFrame->stVFrame.pu8VirAddr[i] = (uint8_t *)CVI_SYS_Mmap(
        drawFrame->stVFrame.u64PhyAddr[i], drawFrame->stVFrame.u32Length[i]);

    CVI_SYS_IonFlushCache(drawFrame->stVFrame.u64PhyAddr[i],
                          drawFrame->stVFrame.pu8VirAddr[i],
                          drawFrame->stVFrame.u32Length[i]);
    do_unmap = true;
  }

  for (size_t i = 0; i < meta->size; i++) {
    TDLBrush brush = brushes[i];
    color_rgb rgb_color;
    rgb_color.r = brush.color.r;
    rgb_color.g = brush.color.g;
    rgb_color.b = brush.color.b;

    int thickness = 1;
    if ((brush.size % 2) != 0) {
      brush.size += 1;
    }

    TDLBox bbox = meta->info[i].box;

    if (drawFrame->stVFrame.enPixelFormat == PIXEL_FORMAT_NV21 ||
        drawFrame->stVFrame.enPixelFormat == PIXEL_FORMAT_NV12) {
      DrawRect<FORMAT_NV21>(drawFrame, bbox.x1, bbox.x2, bbox.y1, bbox.y2,
                            meta->info[i].name, rgb_color, thickness, drawText);
    } else {
      DrawRect<FORMAT_YUV_420P>(drawFrame, bbox.x1, bbox.x2, bbox.y1, bbox.y2,
                                meta->info[i].name, rgb_color, thickness,
                                drawText);
    }
  }

  if (do_unmap) {
    for (int i = 0; i < 3; i++) {
      CVI_U32 u32DataLen =
          drawFrame->stVFrame.u32Stride[i] * drawFrame->stVFrame.u32Height;
      if (u32DataLen == 0) {
        continue;
      }
      CVI_SYS_Munmap((void *)drawFrame->stVFrame.pu8VirAddr[i],
                     drawFrame->stVFrame.u32Length[i]);
    }

    drawFrame->stVFrame.pu8VirAddr[0] = NULL;
    drawFrame->stVFrame.pu8VirAddr[1] = NULL;
    drawFrame->stVFrame.pu8VirAddr[2] = NULL;
  }
  return 0;
}

int32_t DrawObjRect(const TDLObject *meta, void *frame, const bool drawText,
                    TDLBrush brush) {
  if (meta->size <= 0) return 0;

  std::vector<TDLBrush> brushes(meta->size, brush);
  return DrawMeta(meta, (VIDEO_FRAME_INFO_S *)frame, drawText, brushes);
}

int32_t DrawFaceRect(const TDLFace *meta, void *frame, const bool drawText,
                     TDLBrush brush) {
  if (meta->size <= 0) return 0;

  std::vector<TDLBrush> brushes(meta->size, brush);
  return DrawMeta(meta, (VIDEO_FRAME_INFO_S *)frame, drawText, brushes);
}

int32_t ObjectWriteText(char *name, int x, int y, void *frame, TDLBrush brush) {
  return WriteText(name, x, y, (VIDEO_FRAME_INFO_S *)frame, brush);
}

int32_t DrawLine(box_t *lines, int32_t num, void *frame, TDLBrush brush) {
  if (num <= 0 || lines == NULL || frame == NULL) {
    return 0;
  }

  VIDEO_FRAME_INFO_S *drawFrame = (VIDEO_FRAME_INFO_S *)frame;
  if (drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV21 &&
      drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV12 &&
      drawFrame->stVFrame.enPixelFormat != PIXEL_FORMAT_YUV_PLANAR_420) {
    LOGE("Only NV21, NV12 and YUV_PLANAR_420 are supported in DrawLine\n");
    return -1;
  }

  color_rgb rgb_color = brush.color;
  if (rgb_color.r == -1) rgb_color.r = DEFAULT_RECT_COLOR_R;
  if (rgb_color.g == -1) rgb_color.g = DEFAULT_RECT_COLOR_G;
  if (rgb_color.b == -1) rgb_color.b = DEFAULT_RECT_COLOR_B;

  uint8_t color_y = (uint8_t)GetYuvColor(PLANE_Y, &rgb_color);
  uint8_t color_u = (uint8_t)GetYuvColor(PLANE_U, &rgb_color);
  uint8_t color_v = (uint8_t)GetYuvColor(PLANE_V, &rgb_color);
  int thickness = max(brush.size, 2);

  bool do_unmap = false;
  for (int i = 0; i < 3; ++i) {
    CVI_U32 u32DataLen =
        drawFrame->stVFrame.u32Stride[i] * drawFrame->stVFrame.u32Height;
    if (u32DataLen == 0) {
      continue;
    }
    drawFrame->stVFrame.pu8VirAddr[i] = (uint8_t *)CVI_SYS_Mmap(
        drawFrame->stVFrame.u64PhyAddr[i], drawFrame->stVFrame.u32Length[i]);
    CVI_SYS_IonFlushCache(drawFrame->stVFrame.u64PhyAddr[i],
                          drawFrame->stVFrame.pu8VirAddr[i],
                          drawFrame->stVFrame.u32Length[i]);
    do_unmap = true;
  }

  bool is_planar =
      (drawFrame->stVFrame.enPixelFormat == PIXEL_FORMAT_YUV_PLANAR_420);

  for (int k = 0; k < num; k++) {
    int x1 = (int)lines[k].x1, y1 = (int)lines[k].y1;
    int x2 = (int)lines[k].x2, y2 = (int)lines[k].y2;

    // Y plane - full resolution
    DrawCanvas y_plane = ImageDraw::canvasFromBuffer(
        drawFrame->stVFrame.pu8VirAddr[0], drawFrame->stVFrame.u32Width,
        drawFrame->stVFrame.u32Height, 1, drawFrame->stVFrame.u32Stride[0]);
    ImageDraw::line(y_plane, x1, y1, x2, y2,
                    DrawColor{color_y, color_y, color_y}, thickness);

    int thickness_half = max(thickness / 2, 1);
    const uint32_t half_w = drawFrame->stVFrame.u32Width / 2;
    const uint32_t half_h = drawFrame->stVFrame.u32Height / 2;
    if (is_planar) {
      // U plane - half resolution
      DrawCanvas u_plane = ImageDraw::canvasFromBuffer(
          drawFrame->stVFrame.pu8VirAddr[1], half_w, half_h, 1,
          drawFrame->stVFrame.u32Stride[1]);
      ImageDraw::line(u_plane, x1 / 2, y1 / 2, x2 / 2, y2 / 2,
                      DrawColor{color_u, color_u, color_u}, thickness_half);

      // V plane - half resolution
      DrawCanvas v_plane = ImageDraw::canvasFromBuffer(
          drawFrame->stVFrame.pu8VirAddr[2], half_w, half_h, 1,
          drawFrame->stVFrame.u32Stride[2]);
      ImageDraw::line(v_plane, x1 / 2, y1 / 2, x2 / 2, y2 / 2,
                      DrawColor{color_v, color_v, color_v}, thickness_half);
    } else {
      // UV plane (interleaved) - half resolution
      DrawCanvas uv_plane = ImageDraw::canvasFromBuffer(
          drawFrame->stVFrame.pu8VirAddr[1], half_w, half_h, 2,
          drawFrame->stVFrame.u32Stride[1]);
      ImageDraw::line(uv_plane, x1 / 2, y1 / 2, x2 / 2, y2 / 2,
                      DrawColor{color_v, color_u, 0}, thickness_half);
    }
  }

  if (do_unmap) {
    for (int i = 0; i < 3; i++) {
      CVI_U32 u32DataLen =
          drawFrame->stVFrame.u32Stride[i] * drawFrame->stVFrame.u32Height;
      if (u32DataLen == 0) {
        continue;
      }
      CVI_SYS_Munmap((void *)drawFrame->stVFrame.pu8VirAddr[i],
                     drawFrame->stVFrame.u32Length[i]);
    }
    drawFrame->stVFrame.pu8VirAddr[0] = NULL;
    drawFrame->stVFrame.pu8VirAddr[1] = NULL;
    drawFrame->stVFrame.pu8VirAddr[2] = NULL;
  }

  return 0;
}
#endif
