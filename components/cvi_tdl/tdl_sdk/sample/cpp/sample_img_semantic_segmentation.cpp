
#include "tdl_model_factory.hpp"

void visualize_mask(std::shared_ptr<ModelSegmentationInfo> seg_meta,
                    const std::string &str_img_name) {
  uint32_t output_width = seg_meta->output_width;
  uint32_t output_height = seg_meta->output_height;

  // x 50 to visualize (saturating, like cv::Mat::convertTo)
  std::vector<uint8_t> dst(static_cast<size_t>(output_width) * output_height);
  for (size_t i = 0; i < dst.size(); i++) {
    int v = seg_meta->class_id[i] * 50;
    dst[i] = static_cast<uint8_t>(v > 255 ? 255 : v);
  }
  ImageFactory::writeImageFromBuffer(str_img_name, output_width, output_height,
                                     1, dst.data(), 0, false);
}

int main(int argc, char **argv) {
  if (argc != 3) {
    printf("Usage: %s <model_dir> <image_path> \n", argv[0]);
    return -1;
  }
  std::string model_dir = argv[1];
  std::string image_path = argv[2];

  std::shared_ptr<BaseImage> image1 = ImageFactory::readImage(image_path);
  if (!image1) {
    printf("Failed to create image1\n");
    return -1;
  }

  TDLModelFactory &model_factory = TDLModelFactory::getInstance();
  model_factory.loadModelConfig();
  model_factory.setModelDir(model_dir);
  std::shared_ptr<BaseModel> model_seg =
      model_factory.getModel(ModelType::TOPFORMER_SEG_PERSON_FACE_VEHICLE);
  if (!model_seg) {
    printf("Failed to create model_seg\n");
    return -1;
  }
  std::vector<std::shared_ptr<ModelOutputInfo>> out_datas;
  std::vector<std::shared_ptr<BaseImage>> input_images = {image1};
  model_seg->inference(input_images, out_datas);

  for (size_t i = 0; i < out_datas.size(); i++) {
    std::shared_ptr<ModelSegmentationInfo> seg_meta =
        std::static_pointer_cast<ModelSegmentationInfo>(out_datas[i]);

    visualize_mask(seg_meta, "topfoemer_seg_mask.png");

    for (uint32_t x = 0; x < seg_meta->output_height; ++x) {
      for (uint32_t y = 0; y < seg_meta->output_width; ++y) {
        printf("%d ", (int)seg_meta->class_id[x * seg_meta->output_width + y]);
      }
      printf("\n");
    }
  }

  return 0;
}
