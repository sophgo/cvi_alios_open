
#include "tdl_model_factory.hpp"
#include "utils/image_draw.hpp"

void visualize_face_detection(std::shared_ptr<BaseImage> image,
                              std::shared_ptr<ModelBoxLandmarkInfo> face_meta,
                              const std::string &str_img_name) {
  DrawCanvas canvas;
  if (ImageDraw::canvasFromImage(image, canvas) != 0) {
    printf("Failed to get drawable canvas\n");
    return;
  }
  for (size_t i = 0; i < face_meta->box_landmarks.size(); i++) {
    ImageDraw::rectangle(canvas, int(face_meta->box_landmarks[i].x1),
                         int(face_meta->box_landmarks[i].y1),
                         int(face_meta->box_landmarks[i].x2),
                         int(face_meta->box_landmarks[i].y2), DrawColors::kRed,
                         2);
    for (size_t j = 0; j < face_meta->box_landmarks[i].landmarks_x.size();
         j++) {
      ImageDraw::circle(canvas, int(face_meta->box_landmarks[i].landmarks_x[j]),
                        int(face_meta->box_landmarks[i].landmarks_y[j]), 3,
                        DrawColors::kRed, -1);
    }
  }
  ImageFactory::writeImage(str_img_name, image);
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
  } else {
    printf("image readed,width:%d,height:%d\n", image1->getWidth(),
           image1->getHeight());
  }

  TDLModelFactory &model_factory = TDLModelFactory::getInstance();
  model_factory.loadModelConfig();
  model_factory.setModelDir(model_dir);
  std::shared_ptr<BaseModel> model_fd =
      model_factory.getModel(ModelType::SCRFD_DET_FACE);
  if (!model_fd) {
    printf("Failed to create model_fd\n");
    return -1;
  }

  std::vector<std::shared_ptr<ModelOutputInfo>> out_datas;
  std::vector<std::shared_ptr<BaseImage>> input_images = {image1};
  model_fd->inference(input_images, out_datas);

  for (size_t i = 0; i < out_datas.size(); i++) {
    std::shared_ptr<ModelBoxLandmarkInfo> face_meta =
        std::static_pointer_cast<ModelBoxLandmarkInfo>(out_datas[i]);

    if (face_meta->box_landmarks.size() == 0) {
      printf("No face detected\n");

    } else {
      for (size_t j = 0; j < face_meta->box_landmarks.size(); j++) {
        printf("face_%ld,box= [%f, %f, %f, %f],score= %f\n", j,
               face_meta->box_landmarks[j].x1, face_meta->box_landmarks[j].y1,
               face_meta->box_landmarks[j].x2, face_meta->box_landmarks[j].y2,
               face_meta->box_landmarks[j].score);
      }
    }
    char sz_img_name[128];
    sprintf(sz_img_name, "face_detection_%ld.jpg", i);
    visualize_face_detection(image1, face_meta, sz_img_name);
  }

  return 0;
}
