#include "image/base_image.hpp"
#ifdef HAVE_OPENCV
#include <opencv2/opencv.hpp>
#include "image/opencv_image.hpp"
#endif
#include "utils/common_utils.hpp"
#include "utils/image_alignment.hpp"
#include "utils/tdl_log.hpp"
#if not defined(__BM168X__) && not defined(__CMODEL_CV181X__) && \
    not defined(__CMODEL_CV184X__)
#include "image/vpss_image.hpp"
#endif
#if defined(__BM168X__)
#include "image/bmcv_image.hpp"
#endif
std::shared_ptr<BaseImage> ImageFactory::createImage(
    uint32_t width, uint32_t height, ImageFormat imageFormat,
    TDLDataType pixDataType, bool alloc_memory, InferencePlatform platform,
    ImageType imageType) {
  if (platform == InferencePlatform::UNKOWN ||
      platform == InferencePlatform::AUTOMATIC) {
    platform = CommonUtils::getPlatform();
  }
  LOGI(
      "createImage,width:%d,height:%d,imageFormat:%d,pixDataType:%d,alloc_"
      "memory:%d,platform:%d",
      width, height, imageFormat, pixDataType, alloc_memory, platform);

  if (imageFormat == ImageFormat::GRAY && pixDataType != TDLDataType::UINT8) {
    LOGI("create base image");
    std::shared_ptr<BaseImage> img =
        std::make_shared<BaseImage>(ImageType::RAW_FRAME);
    int32_t ret =
        img->prepareImageInfo(width, height, imageFormat, pixDataType);
    std::shared_ptr<BaseMemoryPool> memory_pool =
        MemoryPoolFactory::createMemoryPool();
    img->setMemoryPool(memory_pool);

    ret = img->allocateMemory();
    if (ret != 0) {
      LOGE("allocateMemory failed");
      return nullptr;
    }
    return img;
  }

  switch (platform) {
    case InferencePlatform::CVITEK:
    case InferencePlatform::CV186X:
    case InferencePlatform::CV184X:
#if not defined(__BM168X__) && not defined(__CMODEL_CV181X__) && \
    not defined(__CMODEL_CV184X__)
      LOGI("create VPSSImage");
      return std::make_shared<VPSSImage>(width, height, imageFormat,
                                         pixDataType, alloc_memory, nullptr,
                                         imageType);
#else
      return nullptr;
#endif
    case InferencePlatform::BM168X:
#if defined(USE_BMCV)
      LOGI("create BmCVImage");
      return std::make_shared<BmCVImage>(width, height, imageFormat,
                                         pixDataType, alloc_memory);
#elif defined(HAVE_OPENCV)
      LOGI("create OpenCVImage");
      return std::make_shared<OpenCVImage>(width, height, imageFormat,
                                           pixDataType, alloc_memory);
#else
      return nullptr;
#endif
    case InferencePlatform::CMODEL_CV181X:
    case InferencePlatform::CMODEL_CV184X:
#if defined(HAVE_OPENCV)
      LOGI("create OpenCVImage");
      return std::make_shared<OpenCVImage>(width, height, imageFormat,
                                           pixDataType, alloc_memory);
#else
      return nullptr;
#endif
    default:
      return nullptr;
  }
}

std::shared_ptr<BaseImage> ImageFactory::readImage(const std::string& file_path,
                                                   ImageFormat image_format,
                                                   InferencePlatform platform) {
  if (platform == InferencePlatform::UNKOWN ||
      platform == InferencePlatform::AUTOMATIC) {
    platform = CommonUtils::getPlatform();
  }

  // stb decodes to packed RGB (or gray); OpenCV used to give BGR, so the
  // BGR_PACKED branch now does the channel swap instead of the RGB one.
  uint32_t channels = 0;
  switch (image_format) {
    case ImageFormat::BGR_PACKED:
    case ImageFormat::RGB_PACKED:
      channels = 3;
      break;
    case ImageFormat::GRAY:
      channels = 1;
      break;
    default:
      LOGE("Unsupported image format: %d", static_cast<int>(image_format));
      return nullptr;
  }

  std::vector<uint8_t> pixels;
  uint32_t width = 0, height = 0;
  if (readImageToBuffer(file_path, channels, pixels, width, height) != 0) {
    LOGE("Failed to load image from file: %s", file_path.c_str());
    return nullptr;
  }

  std::shared_ptr<BaseImage> image = ImageFactory::createImage(
      width, height, image_format, TDLDataType::UINT8, false, platform);
  if (image == nullptr) {
    LOGE("Failed to create image");
    return nullptr;
  }

  int32_t ret = image->allocateMemory();
  if (ret != 0) {
    LOGE("Failed to allocate memory");
    return nullptr;
  }

  const uint32_t stride = image->getStrides()[0];
  const size_t row_bytes = static_cast<size_t>(width) * channels;
  uint8_t* ptr_dst = image->getVirtualAddress()[0];
  const uint8_t* ptr_src = pixels.data();
  if (image_format == ImageFormat::BGR_PACKED) {
    for (uint32_t r = 0; r < height; r++) {
      uint8_t* dst = ptr_dst + static_cast<size_t>(r) * stride;
      const uint8_t* src = ptr_src + r * row_bytes;
      for (uint32_t x = 0; x < width; x++) {
        dst[x * 3 + 0] = src[x * 3 + 2];
        dst[x * 3 + 1] = src[x * 3 + 1];
        dst[x * 3 + 2] = src[x * 3 + 0];
      }
    }
  } else if (stride == row_bytes) {
    memcpy(ptr_dst, ptr_src, row_bytes * height);
  } else {
    for (uint32_t r = 0; r < height; r++) {
      memcpy(ptr_dst + static_cast<size_t>(r) * stride, ptr_src + r * row_bytes,
             row_bytes);
    }
  }

  ret = image->flushCache();

  if (ret != 0) {
    LOGE("Failed to flush cache");
    // return nullptr;
  }
  LOGI("read image done,addr:%lx,ptr[100]:%d", image->getVirtualAddress()[0],
       image->getVirtualAddress()[0][100]);
  return image;
}

int32_t ImageFactory::writeImage(const std::string& file_path,
                                 const std::shared_ptr<BaseImage>& image) {
  if (image == nullptr) {
    LOGE("Image is nullptr");
    return -1;
  }
  if (image->getPixDataType() != TDLDataType::UINT8) {
    LOGE("Image pix data type is not UINT8");
    return -1;
  }

  ImageFormat image_format = image->getImageFormat();
  if (image_format != ImageFormat::BGR_PACKED &&
      image_format != ImageFormat::RGB_PACKED &&
      image_format != ImageFormat::GRAY &&
      image_format != ImageFormat::RGB_PLANAR &&
      image_format != ImageFormat::BGR_PLANAR) {
    LOGE("Image format is not supported,format:%d",
         static_cast<int>(image_format));
    return -1;
  }
  LOGI("to write image,width:%d,height:%d,format:%d,pix_type:%d,addr:%lx",
       image->getWidth(), image->getHeight(), image_format,
       image->getPixDataType(), image->getVirtualAddress()[0]);
  image->invalidateCache();
  const uint32_t width = image->getWidth();
  const uint32_t height = image->getHeight();
  int32_t ret = -1;
  if (image_format == ImageFormat::BGR_PACKED ||
      image_format == ImageFormat::RGB_PACKED) {
    ret = writeImageFromBuffer(
        file_path, width, height, 3, image->getVirtualAddress()[0],
        image->getStrides()[0], image_format == ImageFormat::BGR_PACKED);
  } else if (image_format == ImageFormat::GRAY) {
    ret = writeImageFromBuffer(file_path, width, height, 1,
                               image->getVirtualAddress()[0],
                               image->getStrides()[0], false);
  } else {
    // RGB_PLANAR / BGR_PLANAR: interleave the three planes into packed RGB.
    const bool is_bgr = image_format == ImageFormat::BGR_PLANAR;
    std::vector<uint8_t> packed(static_cast<size_t>(width) * height * 3);
    for (int c = 0; c < 3; c++) {
      const uint8_t* plane = image->getVirtualAddress()[c];
      const uint32_t stride = image->getStrides()[c];
      const int dst_c = is_bgr ? 2 - c : c;
      for (uint32_t r = 0; r < height; r++) {
        const uint8_t* src = plane + static_cast<size_t>(r) * stride;
        uint8_t* dst = packed.data() + (static_cast<size_t>(r) * width) * 3;
        for (uint32_t x = 0; x < width; x++) {
          dst[x * 3 + dst_c] = src[x];
        }
      }
    }
    ret = writeImageFromBuffer(file_path, width, height, 3, packed.data(),
                               width * 3, false);
  }
  if (ret != 0) {
    LOGE("Failed to write image to file: %s", file_path.c_str());
    return -1;
  }
  LOGI(
      "write image to "
      "file,file_path:%s,width:%d,height:%d,stride:%d,addr:%lx",
      file_path.c_str(), image->getWidth(), image->getHeight(),
      image->getStrides()[0], image->getVirtualAddress()[0]);
  return 0;
}

std::shared_ptr<BaseImage> ImageFactory::alignFace(
    const std::shared_ptr<BaseImage>& image, const float* src_landmark_xy,
    const float* dst_landmark_xy, int num_points,
    std::shared_ptr<BaseMemoryPool> memory_pool) {
  if (image == nullptr) {
    LOGE("Image is nullptr");
    return nullptr;
  }

  // 允许支持的输入格式
  if (image->getImageFormat() != ImageFormat::BGR_PACKED &&
      image->getImageFormat() != ImageFormat::RGB_PACKED &&
      image->getImageFormat() != ImageFormat::YUV420SP_VU &&  // NV21
      image->getImageFormat() != ImageFormat::YUV420SP_UV) {  // NV12
    LOGE(
        "only BGR_PACKED or RGB_PACKED or YUV420SP_VU/NV21 or YUV420SP_UV/NV12 "
        "format is supported, current format:%d",
        static_cast<int>(image->getImageFormat()));
    return nullptr;
  }

  int dst_img_size = 112;

  // 若输入为任一 YUV420SP，目标格式统一为 RGB_PACKED
  ImageFormat dst_format =
      (image->getImageFormat() == ImageFormat::YUV420SP_VU ||
       image->getImageFormat() == ImageFormat::YUV420SP_UV)
          ? ImageFormat::RGB_PACKED
          : image->getImageFormat();

  std::shared_ptr<BaseImage> aligned_image = ImageFactory::createImage(
      dst_img_size, dst_img_size, dst_format, TDLDataType::UINT8, false,
      InferencePlatform::AUTOMATIC);
  if (aligned_image == nullptr) {
    LOGE("Failed to create aligned image");
    return nullptr;
  }

  if (memory_pool != nullptr) {
    aligned_image->setMemoryPool(memory_pool);
  }
  int32_t ret = aligned_image->allocateMemory();
  if (ret != 0) {
    LOGE("Failed to allocate memory");
    return nullptr;
  }

  LOGI("dstimg,width:%d,height:%d,stride:%d,addr:%p", dst_img_size,
       dst_img_size, aligned_image->getStrides()[0],
       aligned_image->getVirtualAddress()[0]);

  // 分支一：输入为 YUV420SP（NV12 或 NV21）
  if (image->getImageFormat() == ImageFormat::YUV420SP_VU ||
      image->getImageFormat() == ImageFormat::YUV420SP_UV) {
    // YUV420SP 要求宽高为偶数，向下取整到合法值
    const uint32_t width = image->getWidth() & ~1u;
    const uint32_t height = image->getHeight() & ~1u;

    // image->getVirtualAddress()[0] = Y 平面首地址，[1] = UV/VU 平面首地址；
    // strides[0] 是 Y 步长，strides[1] 是 UV/VU 步长（如有）。
    const uint8_t* src_y = image->getVirtualAddress()[0];
    const uint8_t* src_uv = image->getVirtualAddress()[1];
    const uint32_t y_stride =
        image->getStrides()[0] > 0 ? image->getStrides()[0] : width;
    const uint32_t uv_stride =
        (image->getStrides().size() > 1 && image->getStrides()[1] > 0)
            ? image->getStrides()[1]
            : width;
    const bool u_first = image->getImageFormat() == ImageFormat::YUV420SP_UV;

    std::vector<uint8_t> rgb(static_cast<size_t>(width) * height * 3);
    if (convertYUV420SPToRGB(src_y, y_stride, src_uv, uv_stride, width, height,
                             u_first, rgb.data(), width * 3) != 0) {
      LOGE("yuv420sp to rgb failed");
      return nullptr;
    }

    LOGI("srcimg,width:%d,height:%d,stride:%u,addr:%p", (int)width, (int)height,
         width * 3, rgb.data());

    // 仿射对齐
    tdl_face_warp_affine(rgb.data(), width * 3, (int)width, (int)height,
                         aligned_image->getVirtualAddress()[0],
                         aligned_image->getStrides()[0], dst_img_size,
                         dst_img_size, src_landmark_xy);
    return aligned_image;
  }

  // 分支二：输入为 BGR/RGB 打包
  LOGI("srcimg,width:%d,height:%d,stride:%d,addr:%p", image->getWidth(),
       image->getHeight(), image->getStrides()[0],
       image->getVirtualAddress()[0]);

  tdl_face_warp_affine(image->getVirtualAddress()[0], image->getStrides()[0],
                       image->getWidth(), image->getHeight(),
                       aligned_image->getVirtualAddress()[0],
                       aligned_image->getStrides()[0], dst_img_size,
                       dst_img_size, src_landmark_xy);
  return aligned_image;
}

std::shared_ptr<BaseImage> ImageFactory::alignLicensePlate(
    const std::shared_ptr<BaseImage>& image, const float* src_landmark_xy,
    const float* dst_landmark_xy, int num_points,
    std::shared_ptr<BaseMemoryPool> memory_pool) {
  if (image == nullptr) {
    LOGE("Image is nullptr");
    return nullptr;
  }

  // 允许支持的输入格式
  if (image->getImageFormat() != ImageFormat::BGR_PACKED &&
      image->getImageFormat() != ImageFormat::RGB_PACKED &&
      image->getImageFormat() != ImageFormat::YUV420SP_VU &&  // NV21
      image->getImageFormat() != ImageFormat::YUV420SP_UV) {  // NV12
    LOGE(
        "only BGR_PACKED or RGB_PACKED or YUV420SP_VU/NV21 or YUV420SP_UV/NV12 "
        "format is supported, current format:%d",
        static_cast<int>(image->getImageFormat()));
    return nullptr;
  }

  int dst_img_width = 96;
  int dst_img_height = 24;

  // 若输入为任一 YUV420SP，目标格式统一为 RGB_PACKED
  ImageFormat dst_format =
      (image->getImageFormat() == ImageFormat::YUV420SP_VU ||
       image->getImageFormat() == ImageFormat::YUV420SP_UV)
          ? ImageFormat::RGB_PACKED
          : image->getImageFormat();

  std::shared_ptr<BaseImage> aligned_image = ImageFactory::createImage(
      dst_img_width, dst_img_height, dst_format, TDLDataType::UINT8, false,
      InferencePlatform::AUTOMATIC);
  if (aligned_image == nullptr) {
    LOGE("Failed to create aligned image");
    return nullptr;
  }

  if (memory_pool != nullptr) {
    aligned_image->setMemoryPool(memory_pool);
  }
  int32_t ret = aligned_image->allocateMemory();
  if (ret != 0) {
    LOGE("Failed to allocate memory");
    return nullptr;
  }

  LOGI("dstimg,width:%d,height:%d,stride:%d,addr:%lx", dst_img_width,
       dst_img_height, aligned_image->getStrides()[0],
       aligned_image->getVirtualAddress()[0]);

  // 分支一：输入为 YUV420SP（NV12 或 NV21）
  if (image->getImageFormat() == ImageFormat::YUV420SP_VU ||
      image->getImageFormat() == ImageFormat::YUV420SP_UV) {
    // YUV420SP 要求宽高为偶数，向下取整到合法值
    const uint32_t width = image->getWidth() & ~1u;
    const uint32_t height = image->getHeight() & ~1u;

    const uint8_t* src_y = image->getVirtualAddress()[0];
    const uint8_t* src_uv = image->getVirtualAddress()[1];
    const uint32_t y_stride =
        image->getStrides()[0] > 0 ? image->getStrides()[0] : width;
    const uint32_t uv_stride =
        (image->getStrides().size() > 1 && image->getStrides()[1] > 0)
            ? image->getStrides()[1]
            : width;
    const bool u_first = image->getImageFormat() == ImageFormat::YUV420SP_UV;

    std::vector<uint8_t> rgb(static_cast<size_t>(width) * height * 3);
    if (convertYUV420SPToRGB(src_y, y_stride, src_uv, uv_stride, width, height,
                             u_first, rgb.data(), width * 3) != 0) {
      LOGE("yuv420sp to rgb failed");
      return nullptr;
    }

    LOGI("srcimg,width:%d,height:%d,stride:%u,addr:%p", (int)width, (int)height,
         width * 3, rgb.data());

    tdl_license_plate_warp_affine(
        rgb.data(), width * 3, (int)width, (int)height,
        aligned_image->getVirtualAddress()[0], aligned_image->getStrides()[0],
        dst_img_width, dst_img_height, src_landmark_xy);
    return aligned_image;
  }

  // 分支二：输入为 BGR/RGB 打包
  LOGI("srcimg,width:%d,height:%d,stride:%d,addr:%lx", image->getWidth(),
       image->getHeight(), image->getStrides()[0],
       image->getVirtualAddress()[0]);

  tdl_license_plate_warp_affine(
      image->getVirtualAddress()[0], image->getStrides()[0], image->getWidth(),
      image->getHeight(), aligned_image->getVirtualAddress()[0],
      aligned_image->getStrides()[0], dst_img_width, dst_img_height,
      src_landmark_xy);
  return aligned_image;
}

std::shared_ptr<BaseImage> ImageFactory::wrapVPSSFrame(void* vpss_frame,
                                                       bool own_memory,
                                                       bool is_preprocessed) {
#if not defined(__BM168X__) && not defined(__CMODEL_CV181X__) && \
    not defined(__CMODEL_CV184X__)
  LOGI("create VPSSImage");
  if (vpss_frame == nullptr) {
    LOGE("vpss_frame is nullptr");
    return nullptr;
  }
  (void)own_memory;
  VIDEO_FRAME_INFO_S* vpss_frame_info = (VIDEO_FRAME_INFO_S*)vpss_frame;
  return std::make_shared<VPSSImage>(*vpss_frame_info, is_preprocessed);
#else
  LOGI("not support wrapImage on BM168X");
  return nullptr;
#endif
}

#ifdef HAVE_OPENCV
std::shared_ptr<BaseImage> ImageFactory::wrapMat(void* mat_frame, bool is_rgb) {
  if (mat_frame == nullptr) {
    LOGE("mat_frame is nullptr");
    return nullptr;
  }

  cv::Mat mat = *(cv::Mat*)mat_frame;
  return convertFromMat(mat, is_rgb);
}

std::shared_ptr<BaseImage> ImageFactory::convertFromMat(cv::Mat& mat,
                                                        bool is_rgb) {
  ImageFormat image_format = ImageFormat::BGR_PACKED;
  if (is_rgb) {
    image_format = ImageFormat::RGB_PACKED;
  }
  if (mat.type() != CV_8UC3) {
    LOGE("only RGB_PACK or BGR_PACK image is supported,current type:%d",
         mat.type());
    return nullptr;
  }

#if defined(__BM168X__) || defined(__CMODEL_CV181X__) || \
    defined(__CMODEL_CV184X__)
  return std::make_shared<OpenCVImage>(mat, image_format);
#else
  std::shared_ptr<BaseImage> image = ImageFactory::createImage(
      mat.cols, mat.rows, image_format, TDLDataType::UINT8, false);
  if (image == nullptr) {
    LOGE("Failed to create image");
    return nullptr;
  }

  int32_t ret = image->allocateMemory();
  if (ret != 0) {
    LOGE("Failed to allocate memory");
    return nullptr;
  }
  std::vector<uint8_t*> virtual_addresses = image->getVirtualAddress();
  uint8_t* ptr_dst = virtual_addresses[0];
  uint8_t* ptr_src = mat.data;
  for (int r = 0; r < mat.rows; r++) {
    uint8_t* dst = ptr_dst + r * image->getStrides()[0];
    memcpy(dst, ptr_src + r * mat.step[0], mat.cols * 3);
  }
  ret = image->flushCache();
  if (ret != 0) {
    LOGE("Failed to flush cache");
    return nullptr;
  }
  return image;
#endif
}

int32_t ImageFactory::convertToMat(std::shared_ptr<BaseImage>& image,
                                   cv::Mat& mat, bool& is_rgb) {
  if (image == nullptr) {
    LOGE("Image is nullptr");
    return -1;
  }
  if (image->getImageFormat() != ImageFormat::BGR_PACKED &&
      image->getImageFormat() != ImageFormat::RGB_PACKED &&
      image->getImageFormat() != ImageFormat::GRAY) {
    LOGE(
        "only BGR_PACKED or RGB_PACKED or GRAY format is "
        "supported,current format:%d",
        static_cast<int>(image->getImageFormat()));
    return -1;
  }
  if (image->getImageFormat() == ImageFormat::GRAY &&
      image->getPixDataType() != TDLDataType::UINT8) {
    LOGE("only UINT8 GRAY image can be converted to cv::Mat, current type:%d",
         static_cast<int>(image->getPixDataType()));
    return -1;
  }

  uint32_t width = image->getWidth();
  uint32_t height = image->getHeight();
  uint32_t stride = image->getStrides()[0];
  uint8_t* ptr_src = image->getVirtualAddress()[0];
  is_rgb = image->getImageFormat() == ImageFormat::RGB_PACKED;

  if (image->getImageFormat() == ImageFormat::GRAY) {
    mat = cv::Mat(height, width, CV_8UC1, ptr_src, stride);
  } else {
    mat = cv::Mat(height, width, CV_8UC3, ptr_src, stride);
  }
  return 0;
}
#endif  // HAVE_OPENCV
