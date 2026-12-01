// Image file codec for tdl_sdk, built on the vendored stb headers
// (3rdparty/stb). This is the ONLY translation unit that defines the stb
// implementation; everything else goes through the ImageFactory buffer helpers
// declared in image/base_image.hpp.
//
// stb symbols are kept `static` (STB_IMAGE_STATIC / STB_IMAGE_WRITE_STATIC)
// so libtdl_core never exports stbi_*; on CV181X libcvi_ive_tpu.so already
// exports an older stb and two exported copies would interpose each other.
// The macro set below must stay identical for the Linux and AliOS builds.

#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STB_IMAGE_STATIC
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "image/base_image.hpp"
#include "utils/tdl_log.hpp"

namespace {

std::string lowerExtension(const std::string& file_path) {
  size_t dot = file_path.find_last_of('.');
  size_t slash = file_path.find_last_of('/');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
    return "";
  }
  std::string ext = file_path.substr(dot + 1);
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return ext;
}

// Copy `height` rows of `row_bytes` into a tightly packed buffer, optionally
// swapping channel 0 and 2 (BGR <-> RGB) for 3-channel data.
void packRows(const uint8_t* src, uint32_t src_stride, uint32_t width,
              uint32_t height, uint32_t channels, bool swap_rb,
              std::vector<uint8_t>& dst) {
  const size_t row_bytes = static_cast<size_t>(width) * channels;
  dst.resize(row_bytes * height);
  for (uint32_t r = 0; r < height; ++r) {
    const uint8_t* s = src + static_cast<size_t>(r) * src_stride;
    uint8_t* d = dst.data() + r * row_bytes;
    if (swap_rb && channels == 3) {
      for (uint32_t x = 0; x < width; ++x) {
        d[x * 3 + 0] = s[x * 3 + 2];
        d[x * 3 + 1] = s[x * 3 + 1];
        d[x * 3 + 2] = s[x * 3 + 0];
      }
    } else {
      memcpy(d, s, row_bytes);
    }
  }
}

void appendToVector(void* context, void* data, int size) {
  auto* out = static_cast<std::vector<uint8_t>*>(context);
  const uint8_t* p = static_cast<const uint8_t*>(data);
  out->insert(out->end(), p, p + size);
}

constexpr int kDefaultJpegQuality = 95;  // same default as cv::imwrite

}  // namespace

int32_t ImageFactory::getImageFileSize(const std::string& file_path,
                                       uint32_t& width, uint32_t& height) {
  int w = 0, h = 0, c = 0;
  if (!stbi_info(file_path.c_str(), &w, &h, &c)) {
    LOGE("Failed to read image header: %s (%s)", file_path.c_str(),
         stbi_failure_reason());
    return -1;
  }
  width = static_cast<uint32_t>(w);
  height = static_cast<uint32_t>(h);
  return 0;
}

int32_t ImageFactory::readImageToBuffer(const std::string& file_path,
                                        uint32_t channels,
                                        std::vector<uint8_t>& data,
                                        uint32_t& width, uint32_t& height) {
  if (channels != 1 && channels != 3) {
    LOGE("readImageToBuffer only supports 1 or 3 channels, got %u", channels);
    return -1;
  }
  int w = 0, h = 0, c = 0;
  unsigned char* pixels =
      stbi_load(file_path.c_str(), &w, &h, &c, static_cast<int>(channels));
  if (pixels == nullptr) {
    LOGE("Failed to load image from file: %s (%s)", file_path.c_str(),
         stbi_failure_reason());
    return -1;
  }
  width = static_cast<uint32_t>(w);
  height = static_cast<uint32_t>(h);
  data.assign(pixels, pixels + static_cast<size_t>(w) * h * channels);
  stbi_image_free(pixels);
  return 0;
}

int32_t ImageFactory::writeImageFromBuffer(const std::string& file_path,
                                           uint32_t width, uint32_t height,
                                           uint32_t channels,
                                           const uint8_t* data,
                                           uint32_t stride_bytes, bool is_bgr) {
  if (data == nullptr || width == 0 || height == 0 ||
      (channels != 1 && channels != 3)) {
    LOGE("writeImageFromBuffer invalid args, w:%u h:%u c:%u data:%p", width,
         height, channels, data);
    return -1;
  }
  if (stride_bytes == 0) {
    stride_bytes = width * channels;
  }
  const bool swap_rb = is_bgr && channels == 3;
  const std::string ext = lowerExtension(file_path);

  int ok = 0;
  if (ext == "png") {
    if (!swap_rb) {
      ok = stbi_write_png(file_path.c_str(), width, height, channels, data,
                          static_cast<int>(stride_bytes));
    } else {
      std::vector<uint8_t> packed;
      packRows(data, stride_bytes, width, height, channels, true, packed);
      ok = stbi_write_png(file_path.c_str(), width, height, channels,
                          packed.data(), static_cast<int>(width * channels));
    }
  } else {
    // jpg / bmp writers need tightly packed rows in RGB order.
    const uint8_t* src = data;
    std::vector<uint8_t> packed;
    if (swap_rb || stride_bytes != width * channels) {
      packRows(data, stride_bytes, width, height, channels, swap_rb, packed);
      src = packed.data();
    }
    if (ext == "bmp") {
      ok = stbi_write_bmp(file_path.c_str(), width, height, channels, src);
    } else {
      if (ext != "jpg" && ext != "jpeg") {
        LOGW("Unknown image extension '%s', writing JPEG to %s", ext.c_str(),
             file_path.c_str());
      }
      ok = stbi_write_jpg(file_path.c_str(), width, height, channels, src,
                          kDefaultJpegQuality);
    }
  }
  if (!ok) {
    LOGE("Failed to write image: %s", file_path.c_str());
    return -1;
  }
  return 0;
}

int32_t ImageFactory::encodeJpegFromBuffer(uint32_t width, uint32_t height,
                                           uint32_t channels,
                                           const uint8_t* data,
                                           uint32_t stride_bytes, bool is_bgr,
                                           int quality,
                                           std::vector<uint8_t>& encoded) {
  if (data == nullptr || width == 0 || height == 0 ||
      (channels != 1 && channels != 3)) {
    LOGE("encodeJpegFromBuffer invalid args, w:%u h:%u c:%u data:%p", width,
         height, channels, data);
    return -1;
  }
  if (stride_bytes == 0) {
    stride_bytes = width * channels;
  }
  quality = std::max(1, std::min(100, quality));
  const bool swap_rb = is_bgr && channels == 3;
  const uint8_t* src = data;
  std::vector<uint8_t> packed;
  if (swap_rb || stride_bytes != width * channels) {
    packRows(data, stride_bytes, width, height, channels, swap_rb, packed);
    src = packed.data();
  }
  encoded.clear();
  if (!stbi_write_jpg_to_func(appendToVector, &encoded, width, height, channels,
                              src, quality)) {
    LOGE("JPEG encode failed, w:%u h:%u c:%u", width, height, channels);
    encoded.clear();
    return -1;
  }
  return 0;
}

// ---- Colour conversion helpers ----

int32_t ImageFactory::convertYUV420SPToRGB(const uint8_t* y_plane,
                                           uint32_t y_stride,
                                           const uint8_t* uv_plane,
                                           uint32_t uv_stride, uint32_t width,
                                           uint32_t height, bool u_first,
                                           uint8_t* rgb, uint32_t rgb_stride) {
  if (y_plane == nullptr || uv_plane == nullptr || rgb == nullptr ||
      width < 2 || height < 2) {
    LOGE("convertYUV420SPToRGB invalid args, w:%u h:%u", width, height);
    return -1;
  }
  if (y_stride == 0) y_stride = width;
  if (uv_stride == 0) uv_stride = width;
  if (rgb_stride == 0) rgb_stride = width * 3;
  width &= ~1u;
  height &= ~1u;
  const int u_off = u_first ? 0 : 1;
  const int v_off = u_first ? 1 : 0;
  for (uint32_t r = 0; r < height; ++r) {
    const uint8_t* yrow = y_plane + static_cast<size_t>(r) * y_stride;
    const uint8_t* uvrow = uv_plane + static_cast<size_t>(r / 2) * uv_stride;
    uint8_t* dst = rgb + static_cast<size_t>(r) * rgb_stride;
    for (uint32_t x = 0; x < width; x += 2) {
      const int u = static_cast<int>(uvrow[x + u_off]) - 128;
      const int v = static_cast<int>(uvrow[x + v_off]) - 128;
      const int rr = 409 * v + 128;
      const int gg = -100 * u - 208 * v + 128;
      const int bb = 516 * u + 128;
      for (uint32_t k = 0; k < 2; ++k) {
        const int c = (static_cast<int>(yrow[x + k]) - 16) * 298;
        int r8 = (c + rr) >> 8;
        int g8 = (c + gg) >> 8;
        int b8 = (c + bb) >> 8;
        uint8_t* p = dst + (x + k) * 3;
        p[0] = static_cast<uint8_t>(r8 < 0 ? 0 : (r8 > 255 ? 255 : r8));
        p[1] = static_cast<uint8_t>(g8 < 0 ? 0 : (g8 > 255 ? 255 : g8));
        p[2] = static_cast<uint8_t>(b8 < 0 ? 0 : (b8 > 255 ? 255 : b8));
      }
    }
  }
  return 0;
}

int32_t ImageFactory::convertPackedToGray(const uint8_t* src,
                                          uint32_t src_stride, uint32_t width,
                                          uint32_t height, bool is_bgr,
                                          uint8_t* dst, uint32_t dst_stride) {
  if (src == nullptr || dst == nullptr || width == 0 || height == 0) {
    LOGE("convertPackedToGray invalid args, w:%u h:%u", width, height);
    return -1;
  }
  if (src_stride == 0) src_stride = width * 3;
  if (dst_stride == 0) dst_stride = width;
  const int r_off = is_bgr ? 2 : 0;
  const int b_off = is_bgr ? 0 : 2;
  for (uint32_t r = 0; r < height; ++r) {
    const uint8_t* s = src + static_cast<size_t>(r) * src_stride;
    uint8_t* d = dst + static_cast<size_t>(r) * dst_stride;
    for (uint32_t x = 0; x < width; ++x) {
      d[x] = static_cast<uint8_t>((77 * s[x * 3 + r_off] + 150 * s[x * 3 + 1] +
                                   29 * s[x * 3 + b_off] + 128) >>
                                  8);
    }
  }
  return 0;
}
