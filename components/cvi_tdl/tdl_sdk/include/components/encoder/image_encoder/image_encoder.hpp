#pragma once

#include <vector>
#include "image/base_image.hpp"

// Chip platforms encode JPEG with the hardware VENC. AliOS solutions do not
// link the VENC middleware, so they take the stb software path instead.
#if (defined(__CV181X__) || defined(__CV180X__) || defined(__CV182X__) || \
     defined(__CV183X__) || defined(__CV184X__) || defined(__CV186X__) || \
     defined(__CV190X__)) &&                                              \
    !defined(CONFIG_ALIOS)
#define TDL_IMAGE_ENCODER_USE_VENC
#endif

#ifdef TDL_IMAGE_ENCODER_USE_VENC
#include <cvi_comm_vpss.h>
#include <cvi_errno.h>
#include <cvi_math.h>
#include <cvi_sys.h>
#include <cvi_type.h>
#include "cvi_venc.h"
#include "image/vpss_image.hpp"
#endif

class ImageEncoder {
 public:
  ImageEncoder(int VeChn = 1);
  ~ImageEncoder();
  bool encodeFrame(const std::shared_ptr<BaseImage>& image,
                   std::vector<uint8_t>& encode_img, int jpg_quality = 90);

  int getEncoderMode() { return encoder_mode_; }
  void setEncoderMode(int encoder_mode) { encoder_mode_ = encoder_mode; }

 private:
  int encoder_mode_;
#ifdef TDL_IMAGE_ENCODER_USE_VENC
  VENC_CHN VeChn_;
#endif
};
