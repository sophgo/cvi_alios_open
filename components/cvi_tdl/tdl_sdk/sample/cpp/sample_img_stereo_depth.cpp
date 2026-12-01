#include <fstream>  // 新增：用于文件输出
#include <iomanip>  // 新增：用于控制输出精度
#include "tdl_model_factory.hpp"

// 保存深度数据到 TXT 文件
void save_depth_to_txt(std::shared_ptr<ModelDepthInfo> depth_meta,
                       const std::string &txt_path) {
  std::ofstream outfile(txt_path);
  if (!outfile.is_open()) {
    printf("Failed to open %s for writing\n", txt_path.c_str());
    return;
  }

  // 设置输出精度，保留4位小数
  outfile << std::fixed << std::setprecision(4);

  uint32_t width = depth_meta->w;
  uint32_t height = depth_meta->h;
  float *logits = depth_meta->logits;

  // 写入数据：按行遍历
  for (uint32_t i = 0; i < height; i++) {
    for (uint32_t j = 0; j < width; j++) {
      // logits 是一维数组，需计算线性索引
      float val = logits[i * width + j];
      outfile << val;

      // 列间用空格分隔，最后一列不加空格
      if (j < width - 1) {
        outfile << " ";
      }
    }
    // 每行结束换行
    outfile << "\n";
  }

  outfile.close();
  printf("Depth data saved to %s (Size: %dx%d)\n", txt_path.c_str(), width,
         height);
}

void visualize_depth(std::shared_ptr<ModelDepthInfo> depth_meta,
                     const std::string &str_img_name) {
  uint32_t width = depth_meta->w;
  uint32_t height = depth_meta->h;

  const float *logits = depth_meta->logits;
  const size_t n = static_cast<size_t>(width) * height;

  // 1. min-max 归一化到 0-255
  float min_val = logits[0], max_val = logits[0];
  for (size_t i = 1; i < n; i++) {
    if (logits[i] < min_val) min_val = logits[i];
    if (logits[i] > max_val) max_val = logits[i];
  }
  const float range = max_val - min_val;
  std::vector<uint8_t> depth_map_vis(n);
  for (size_t i = 0; i < n; i++) {
    float v = range > 0 ? (logits[i] - min_val) * 255.0f / range : 0.0f;
    depth_map_vis[i] = static_cast<uint8_t>(v + 0.5f);
  }

  // 2. 保存图像
  ImageFactory::writeImageFromBuffer(str_img_name, width, height, 1,
                                     depth_map_vis.data(), 0, false);
}

int main(int argc, char **argv) {
  if (argc != 4) {
    printf("Usage: %s <model_dir> <left_image_path> <right_image_path>\n",
           argv[0]);
    return -1;
  }
  std::string model_dir = argv[1];
  std::string left_image_path = argv[2];
  std::string right_image_path = argv[3];

  std::shared_ptr<BaseImage> left_image =
      ImageFactory::readImage(left_image_path);
  if (!left_image) {
    printf("Failed to create left image\n");
    return -1;
  }

  std::shared_ptr<BaseImage> right_image =
      ImageFactory::readImage(right_image_path);
  if (!right_image) {
    printf("Failed to create right image\n");
    return -1;
  }

  TDLModelFactory &model_factory = TDLModelFactory::getInstance();
  model_factory.loadModelConfig();
  model_factory.setModelDir(model_dir);
  std::shared_ptr<BaseModel> model_stereo =
      model_factory.getModel(ModelType::DEPTH_ESTIMATION_STEREO);
  if (!model_stereo) {
    printf("Failed to create model_stereo\n");
    return -1;
  }

  std::vector<std::vector<std::shared_ptr<BaseImage>>> input_images;
  std::vector<std::shared_ptr<BaseImage>> stereo_pair = {left_image,
                                                         right_image};
  input_images.push_back(stereo_pair);

  std::vector<std::shared_ptr<ModelOutputInfo>> out_datas;
  model_stereo->inference(input_images, out_datas);

  for (size_t i = 0; i < out_datas.size(); i++) {
    std::shared_ptr<ModelDepthInfo> depth_meta =
        std::static_pointer_cast<ModelDepthInfo>(out_datas[i]);

    printf("Depth map size: %d x %d\n", depth_meta->w, depth_meta->h);

    visualize_depth(depth_meta, "stereo_depth.png");
    // 2. 保存原始数据到 TXT
    save_depth_to_txt(depth_meta, "stereo_depth_data.txt");
    int pix_size = depth_meta->w * depth_meta->h;
    printf("First 10 depth values:\n");
    for (int i = 0; i < std::min(10, pix_size); i++) {
      printf("%.2f ", depth_meta->logits[i]);
    }
    printf("\n");
  }

  return 0;
}
