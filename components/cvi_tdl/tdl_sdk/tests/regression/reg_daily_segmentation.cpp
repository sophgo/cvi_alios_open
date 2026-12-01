#include <gtest/gtest.h>
#include <fstream>
#include <string>
#include <unordered_map>

#include "cvi_tdl_test.hpp"
#include "image/base_image.hpp"
#include "json.hpp"
#include "regression_utils.hpp"
#include "tdl_model_defs.hpp"
#include "tdl_model_factory.hpp"
#include "utils/tdl_log.hpp"

namespace fs = std::experimental::filesystem;
namespace cvitdl {
namespace unitest {

class SegmentationTestSuite : public CVI_TDLModelTestSuite {
 public:
  SegmentationTestSuite() : CVI_TDLModelTestSuite() {}

  virtual ~SegmentationTestSuite() = default;

  std::shared_ptr<BaseModel> det_;

 protected:
  virtual void SetUp() {
    int32_t ret = TDLModelFactory::getInstance().loadModelConfig();
    if (ret != 0) {
      LOGE("load model config failed");
      return;
    }
    TDLModelFactory::getInstance().setModelDir(m_model_dir);

    std::string model_id = std::string(m_json_object["model_id"]);
    det_ = TDLModelFactory::getInstance().getModel(model_id);
    ASSERT_NE(det_, nullptr);
  }

  virtual void TearDown() {}
  nlohmann::ordered_json convertSegmentationResult(
      const std::string &image_dir, const std::string &img_name,
      const std::string &platform, std::shared_ptr<ModelOutputInfo> &out_data) {
    nlohmann::ordered_json result;

    std::string mask_img_name = img_name.substr(0, img_name.find_last_of(".")) +
                                "_mask_" + platform + ".png";
    std::string mask_img_path = image_dir + "/" + mask_img_name;
    if (out_data->getType() == ModelOutputType::SEGMENTATION) {
      std::shared_ptr<ModelSegmentationInfo> seg_meta =
          std::static_pointer_cast<ModelSegmentationInfo>(out_data);
      uint32_t output_width = seg_meta->output_width;
      uint32_t output_height = seg_meta->output_height;

      result["mask"] = mask_img_name;
      ImageFactory::writeImageFromBuffer(mask_img_path, output_width,
                                         output_height, 1, seg_meta->class_id,
                                         output_width, false);
    } else if (out_data->getType() ==
               ModelOutputType::OBJECT_DETECTION_WITH_SEGMENTATION) {
      std::shared_ptr<ModelBoxSegmentationInfo> obj_meta =
          std::static_pointer_cast<ModelBoxSegmentationInfo>(out_data);
      int mask_height = obj_meta->mask_height;
      int mask_width = obj_meta->mask_width;
      const size_t mask_size = static_cast<size_t>(mask_height) * mask_width;
      std::vector<uint8_t> mask_pred(mask_size, 0);

      for (uint32_t det_index = 0; det_index < obj_meta->box_seg.size();
           det_index++) {
        const uint8_t *mask_item = obj_meta->box_seg[det_index].mask;
        for (size_t k = 0; k < mask_size; k++) {
          mask_pred[k] |= mask_item[k];
        }
        result["mask"] = mask_img_name;
        nlohmann::ordered_json item;
        item["bbox"] = {
            obj_meta->box_seg[det_index].x1, obj_meta->box_seg[det_index].y1,
            obj_meta->box_seg[det_index].x2, obj_meta->box_seg[det_index].y2};
        item["score"] = obj_meta->box_seg[det_index].score;
        item["class_id"] = obj_meta->box_seg[det_index].class_id;
        result["detection"].push_back(item);
      }
      if (!obj_meta->box_seg.empty()) {
        ImageFactory::writeImageFromBuffer(mask_img_path, mask_width,
                                           mask_height, 1, mask_pred.data(),
                                           mask_width, false);
      }
    } else {
      LOGE("Unsupported output type: %d", out_data->getType());
      return result;
    }
    return result;
  }
};

TEST_F(SegmentationTestSuite, accuracy) {
  const float reg_mask_threshold = m_json_object["reg_mask_threshold"];

  std::string image_dir = (m_image_dir / m_json_object["image_dir"]).string();
  std::string platform = get_platform_str();
  CVI_TDLTestContext &context = CVI_TDLTestContext::getInstance();
  TestFlag test_flag = context.getTestFlag();
  nlohmann::ordered_json results;
  if (!checkToGetProcessResult(test_flag, platform, results)) {
    return;
  }
  size_t sample_num = results.size();
  LOGIP("regression sample num: %zu", sample_num);
  for (auto iter = results.begin(); iter != results.end(); iter++) {
    std::string image_path =
        (m_image_dir / m_json_object["image_dir"] / iter.key()).string();

    std::shared_ptr<BaseImage> frame =
        ImageFactory::readImage(image_path, ImageFormat::RGB_PACKED);

    ASSERT_NE(frame, nullptr);
    std::vector<std::shared_ptr<BaseImage>> input_images;
    input_images.push_back(frame);

    std::vector<std::shared_ptr<ModelOutputInfo>> out_data;
    EXPECT_EQ(det_->inference(input_images, out_data), 0);
    EXPECT_EQ(out_data.size(), 1u);

    ModelOutputType out_type = out_data[0]->getType();
    EXPECT_TRUE(out_type == ModelOutputType::SEGMENTATION ||
                out_type ==
                    ModelOutputType::OBJECT_DETECTION_WITH_SEGMENTATION);

    if (test_flag == TestFlag::GENERATE_FUNCTION_RES) {
      nlohmann::ordered_json result = convertSegmentationResult(
          image_dir, iter.key(), platform, out_data[0]);
      iter.value() = result;
      continue;
    }

    auto expected_info = iter.value();
    std::string mask_path =
        (m_image_dir / m_json_object["image_dir"] / expected_info["mask"])
            .string();
    std::vector<uint8_t> mask_pred;
    uint32_t pred_width = 0, pred_height = 0;
    if (out_type == ModelOutputType::OBJECT_DETECTION_WITH_SEGMENTATION) {
      std::vector<std::vector<float>> gt_dets;
      std::vector<std::vector<float>> pred_dets;
      std::shared_ptr<ModelBoxSegmentationInfo> obj_meta =
          std::static_pointer_cast<ModelBoxSegmentationInfo>(out_data[0]);
      auto expected_dets = expected_info["detection"];
      for (const auto &det : expected_dets) {
        gt_dets.push_back({det["bbox"][0], det["bbox"][1], det["bbox"][2],
                           det["bbox"][3], det["score"], det["class_id"]});
      }
      for (uint32_t det_index = 0; det_index < obj_meta->box_seg.size();
           det_index++) {
        pred_dets.push_back(
            {obj_meta->box_seg[det_index].x1, obj_meta->box_seg[det_index].y1,
             obj_meta->box_seg[det_index].x2, obj_meta->box_seg[det_index].y2,
             obj_meta->box_seg[det_index].score,
             float(obj_meta->box_seg[det_index].class_id)});
      }

      const float reg_nms_threshold = m_json_object["reg_nms_threshold"];
      const float reg_score_diff_threshold =
          m_json_object["reg_score_diff_threshold"];

      EXPECT_TRUE(matchObjects(gt_dets, pred_dets, reg_nms_threshold,
                               reg_score_diff_threshold));

      int mask_height = obj_meta->mask_height;
      int mask_width = obj_meta->mask_width;
      pred_width = mask_width;
      pred_height = mask_height;
      const size_t mask_size = static_cast<size_t>(mask_height) * mask_width;
      mask_pred.assign(mask_size, 0);

      for (uint32_t i = 0; i < obj_meta->box_seg.size(); i++) {
        const uint8_t *src = obj_meta->box_seg[i].mask;
        for (size_t k = 0; k < mask_size; k++) {
          mask_pred[k] |= src[k];
        }
      }

    } else if (out_type == ModelOutputType::SEGMENTATION) {
      std::shared_ptr<ModelSegmentationInfo> seg_meta =
          std::static_pointer_cast<ModelSegmentationInfo>(out_data[0]);
      uint32_t output_width = seg_meta->output_width;
      uint32_t output_height = seg_meta->output_height;
      pred_width = output_width;
      pred_height = output_height;
      mask_pred.assign(seg_meta->class_id,
                       seg_meta->class_id +
                           static_cast<size_t>(output_width) * output_height);

    } else {
      std::cout << "Unsupported output type: " << static_cast<int>(out_type)
                << std::endl;
      EXPECT_TRUE(0);
      return;
    }
    std::vector<uint8_t> mask_gt;
    uint32_t gt_width = 0, gt_height = 0;
    int32_t read_ret = ImageFactory::readImageToBuffer(mask_path, 1, mask_gt,
                                                       gt_width, gt_height);
    EXPECT_TRUE(read_ret == 0 && !mask_gt.empty() && !mask_pred.empty());
    EXPECT_TRUE(gt_width == pred_width && gt_height == pred_height);
    if (read_ret != 0 || gt_width != pred_width || gt_height != pred_height) {
      continue;
    }

    EXPECT_TRUE(matchSegmentation(mask_gt.data(), mask_pred.data(), gt_width,
                                  gt_height, reg_mask_threshold));
  }  // end for

  if (test_flag == TestFlag::GENERATE_FUNCTION_RES) {
    m_json_object[platform] = results;
    writeJsonFile(context.getJsonFilePath().string(), m_json_object);
  }
}

TEST_F(SegmentationTestSuite, performance) {
  std::string model_path = m_model_dir.string() + "/" + gen_model_dir() + "/" +
                           m_json_object["model_name"].get<std::string>() +
                           gen_model_suffix();

  std::string image_dir = (m_image_dir / m_json_object["image_dir"]).string();
  std::string platform = get_platform_str();
  CVI_TDLTestContext &context = CVI_TDLTestContext::getInstance();
  TestFlag test_flag = context.getTestFlag();
  nlohmann::ordered_json results;
  if (!checkToGetProcessResult(test_flag, platform, results)) {
    return;
  }
  if (results.empty()) {
    LOGIP("performance: no images available, skip");
    return;
  }

  auto iter = results.begin();
  std::string image_path =
      (m_image_dir / m_json_object["image_dir"] / iter.key()).string();
  std::shared_ptr<BaseImage> frame =
      ImageFactory::readImage(image_path, ImageFormat::RGB_PACKED);
  ASSERT_NE(frame, nullptr);

  run_performance(model_path, frame, det_);

}  // end of test
}  // namespace unitest
}  // namespace cvitdl
