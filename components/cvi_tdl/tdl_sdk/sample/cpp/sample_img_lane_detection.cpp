
#include "tdl_model_factory.hpp"
#include "utils/image_draw.hpp"

void visualize_lane_detection(std::shared_ptr<BaseImage> image,
                              std::shared_ptr<ModelBoxLandmarkInfo> obj_meta,
                              const std::string &save_path) {
  DrawCanvas canvas;
  if (ImageDraw::canvasFromImage(image, canvas) != 0) {
    std::cout << "Failed to get drawable canvas" << std::endl;
    return;
  }

  for (size_t i = 0; i < obj_meta->box_landmarks.size(); i++) {
    int x0 = (int)obj_meta->box_landmarks[i].landmarks_x[0];
    int y0 = (int)obj_meta->box_landmarks[i].landmarks_y[0];
    int x1 = (int)obj_meta->box_landmarks[i].landmarks_x[1];
    int y1 = (int)obj_meta->box_landmarks[i].landmarks_y[1];

    ImageDraw::line(canvas, x0, y0, x1, y1, DrawColors::kGreen, 3);
  }

  ImageFactory::writeImage(save_path, image);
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
  std::shared_ptr<BaseModel> model_od =
      model_factory.getModel(ModelType::LSTR_DET_LANE);
  if (!model_od) {
    printf("Failed to create model_od\n");
    return -1;
  }
  std::vector<std::shared_ptr<ModelOutputInfo>> out_datas;
  std::vector<std::shared_ptr<BaseImage>> input_images = {image1};
  model_od->inference(input_images, out_datas);

  for (size_t i = 0; i < out_datas.size(); i++) {
    std::shared_ptr<ModelBoxLandmarkInfo> obj_meta =
        std::static_pointer_cast<ModelBoxLandmarkInfo>(out_datas[i]);

    // uint32_t image_width = input_images[i]->getWidth();
    // uint32_t image_height = input_images[i]->getHeight();

    if (obj_meta->box_landmarks.size() == 0) {
      printf("No object detected\n");
    } else {
      for (size_t j = 0; j < obj_meta->box_landmarks.size(); j++) {
        printf("lane %ld\n", j);
        for (int k = 0; k < 2; k++) {
          printf("%d: %f %f\n", k, obj_meta->box_landmarks[j].landmarks_x[k],
                 obj_meta->box_landmarks[j].landmarks_y[k]);
        }
      }
    }
    visualize_lane_detection(image1, obj_meta, "lstr_lane_detection.jpg");
  }

  return 0;
}
