#include "encoder/image_encoder/image_encoder.hpp"
#include "image/base_image.hpp"

#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

ImageEncoder::ImageEncoder(int VeChn) {
#ifdef TDL_IMAGE_ENCODER_USE_VENC

  VENC_RECV_PIC_PARAM_S stRecvParam;
  VENC_CHN_ATTR_S stAttr;

  VENC_JPEG_PARAM_S stJpegParam;
  VeChn_ = VeChn;

  if (CVI_SUCCESS == CVI_VENC_GetChnAttr(VeChn_, &stAttr)) {
    printf("venc channel %d have been init \n", VeChn_);
  }

  memset(&stAttr, 0, sizeof(VENC_CHN_ATTR_S));
  stAttr.stVencAttr.enType = PT_JPEG;        // payload类型
  stAttr.stVencAttr.u32MaxPicWidth = 2560;   // 影像最大编码宽度
  stAttr.stVencAttr.u32MaxPicHeight = 1440;  // 影像最大编码高度
  stAttr.stVencAttr.u32PicHeight = 64;
  // src_frame->stVFrame.u32Height;  // 编码影像宽度
  stAttr.stVencAttr.u32PicWidth = 64;        // 编码影像高度
  stAttr.stVencAttr.u32BufSize = 128 * 128;  // Encoded bitstream buffer大小
  stAttr.stVencAttr.u32Profile = H264E_PROFILE_BASELINE;  // 编码的等级
  stAttr.stVencAttr.bByFrame =
      CVI_TRUE;  // Encoded bitstream收集方式
                 // CVI_TRUE: 以帧为主；CVI_FALSE:以封包为主

  stAttr.stGopAttr.enGopMode = VENC_GOPMODE_NORMALP;
  stAttr.stGopAttr.stNormalP.s32IPQpDelta = 0;
  stAttr.stVencAttr.stAttrJpege.bSupportDCF = CVI_FALSE;
  stAttr.stVencAttr.stAttrJpege.enReceiveMode = VENC_PIC_RECEIVE_SINGLE;
  stAttr.stVencAttr.stAttrJpege.stMPFCfg.u8LargeThumbNailNum = 0;

  // set channel
  CVI_VENC_CreateChn(VeChn_, &stAttr);

  CVI_VENC_GetJpegParam(VeChn_, &stJpegParam);
  stJpegParam.u32Qfactor = 20;
  CVI_VENC_SetJpegParam(VeChn_, &stJpegParam);
  stRecvParam.s32RecvPicNum = -1;
  CVI_VENC_StartRecvFrame(VeChn_, &stRecvParam);

#endif
}

ImageEncoder::~ImageEncoder() {
#ifdef TDL_IMAGE_ENCODER_USE_VENC
  CVI_VENC_StopRecvFrame(VeChn_);
  CVI_VENC_ResetChn(VeChn_);
  CVI_VENC_DestroyChn(VeChn_);
#endif
}

bool ImageEncoder::encodeFrame(const std::shared_ptr<BaseImage>& image,
                               std::vector<uint8_t>& encode_img,
                               int jpg_quality) {
  if (!image) {
    std::cerr << "[ImageEncoder] Error: input image is nullptr.\n";
    return false;
  }

#ifdef TDL_IMAGE_ENCODER_USE_VENC

  // 允许 NV21(VU) 与 NV12(UV)
  if (image->getImageFormat() != ImageFormat::YUV420SP_VU &&
      image->getImageFormat() != ImageFormat::YUV420SP_UV) {
    std::cerr << "[ImageEncoder] Error: image format is not YUV420SP_VU/UV.\n";
    return false;
  }

  VIDEO_FRAME_INFO_S* src_frame =
      static_cast<VIDEO_FRAME_INFO_S*>(image->getInternalData());
  if (!src_frame) {
    std::cerr << "getFrame() failed!\n";
    return false;
  }

  VENC_STREAM_S stStream;
  VENC_PACK_S* pstPack;
  VENC_CHN_ATTR_S stAttr;

  // 获取并设置编码属性（宽高、缓冲等）
  CVI_VENC_GetChnAttr(VeChn_, &stAttr);
  stAttr.stVencAttr.u32PicHeight = src_frame->stVFrame.u32Height;
  stAttr.stVencAttr.u32PicWidth = src_frame->stVFrame.u32Width;

  if (src_frame->stVFrame.u32Height >= 540) {
    stAttr.stVencAttr.u32BufSize =
        src_frame->stVFrame.u32Height * src_frame->stVFrame.u32Width / 4;
  }
  VENC_JPEG_PARAM_S stJpegParam, *pstJpegParam = &stJpegParam;
  CVI_S32 s32Ret = CVI_VENC_GetJpegParam(VeChn_, pstJpegParam);
  if (s32Ret != CVI_SUCCESS) {
    return false;
  }
  pstJpegParam->u32Qfactor = jpg_quality;  // 使用传入质量
  s32Ret = CVI_VENC_SetJpegParam(VeChn_, pstJpegParam);
  if (s32Ret != CVI_SUCCESS) {
    return false;
  }

  // 如需区分 NV12/NV21，可在创建编码通道时设置 stAttr.stVencAttr.enPixelFormat
  // 这里只保留尺寸与质量的调整
  CVI_VENC_SetChnAttr(VeChn_, &stAttr);

  // 送帧到硬件
  CVI_VENC_SendFrame(VeChn_, src_frame, 2000);

  // 申请包
  stStream.pstPack = (VENC_PACK_S*)malloc(sizeof(VENC_PACK_S) * 8);
  if (!stStream.pstPack) {
    std::cerr << "[ImageEncoder] Error: malloc pack fail\n";
    return false;
  }

  // 取码流
  int ret = CVI_VENC_GetStream(VeChn_, &stStream, 2000);
  if (ret != 0) {
    std::cerr << "[ImageEncoder] CVI_VENC_GetStream failed, ret=" << ret
              << std::endl;
    free(stStream.pstPack);
    stStream.pstPack = NULL;
    return false;
  }

  // 计算总长度
  uint32_t total_len = 0;
  for (uint32_t i = 0; i < stStream.u32PackCount; i++) {
    pstPack = &stStream.pstPack[i];
    total_len += (pstPack->u32Len - pstPack->u32Offset);
  }

  // 拷贝输出
  encode_img.resize(total_len);
  uint32_t offset = 0;
  for (uint32_t j = 0; j < stStream.u32PackCount; j++) {
    pstPack = &stStream.pstPack[j];
    uint32_t pack_len = pstPack->u32Len - pstPack->u32Offset;
    memcpy(encode_img.data() + offset, pstPack->pu8Addr + pstPack->u32Offset,
           pack_len);
    offset += pack_len;
  }

  // 释放码流
  CVI_VENC_ReleaseStream(VeChn_, &stStream);
  if (stStream.pstPack != NULL) {
    free(stStream.pstPack);
    stStream.pstPack = NULL;
  }
  return true;

#else
  // 非芯片平台：支持 BGR/RGB，及 NV12/NV21，走 stb 软编
  encode_img.clear();

  auto fmt = image->getImageFormat();
  const uint32_t width = image->getWidth();
  const uint32_t height = image->getHeight();

  if (fmt == ImageFormat::BGR_PACKED || fmt == ImageFormat::RGB_PACKED) {
    if (ImageFactory::encodeJpegFromBuffer(
            width, height, 3, image->getVirtualAddress()[0],
            image->getStrides()[0], fmt == ImageFormat::BGR_PACKED, jpg_quality,
            encode_img) != 0) {
      std::cerr << "[ImageEncoder] Error: jpeg encode failed.\n";
      return false;
    }
    return true;
  }

  if (fmt != ImageFormat::YUV420SP_VU && fmt != ImageFormat::YUV420SP_UV) {
    std::cerr
        << "[ImageEncoder] Error: unsupported image format on non-chip path.\n";
    return false;
  }

  // NV12/NV21 -> packed RGB (BT.601 limited range, integer), then encode.
  const uint8_t* src_y =
      reinterpret_cast<const uint8_t*>(image->getVirtualAddress()[0]);
  const uint8_t* src_uv =
      reinterpret_cast<const uint8_t*>(image->getVirtualAddress()[1]);
  const uint32_t y_stride =
      image->getStrides()[0] > 0 ? image->getStrides()[0] : width;
  const uint32_t uv_stride =
      (image->getStrides().size() > 1 && image->getStrides()[1] > 0)
          ? image->getStrides()[1]
          : width;
  const bool u_first = (fmt == ImageFormat::YUV420SP_UV);  // NV12

  std::vector<uint8_t> rgb(static_cast<size_t>(width) * height * 3);
  if (ImageFactory::convertYUV420SPToRGB(src_y, y_stride, src_uv, uv_stride,
                                         width, height, u_first, rgb.data(),
                                         width * 3) != 0) {
    std::cerr << "[ImageEncoder] Error: yuv to rgb failed.\n";
    return false;
  }

  if (ImageFactory::encodeJpegFromBuffer(width, height, 3, rgb.data(),
                                         width * 3, false, jpg_quality,
                                         encode_img) != 0) {
    std::cerr << "[ImageEncoder] Error: jpeg encode failed.\n";
    return false;
  }
  return true;
#endif
}
