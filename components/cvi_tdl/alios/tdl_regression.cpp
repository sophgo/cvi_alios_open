/*
 * AliOS port of the tdl_sdk detection regression (tests/regression/reg_daily_det.cpp).
 *
 * Runs on the board as the CLI command `tdl_reg` (see solutions/tdl_sample/sample/sample_cli.c):
 *
 *   tdl_reg <json_stem>... [-r <root>] [-n <loops>]
 *   tdl_reg all            [-r <root>] [-n <loops>]
 *
 * Layout under <root> (default /mnt/sd/1105-wrk-p3-alios) mirrors the Linux
 * regression (model_dir=<root>, dataset_dir=<root>/aisdk_daily_regression):
 *   <root>/cv190x/<model_name>_cv190x.cvimodel
 *   <root>/aisdk_daily_regression/json/<json_stem>.json
 *   <root>/aisdk_daily_regression/<image_dir>/<image>
 *
 * Accuracy: same flow and the same matchObjects() rule as Linux (class_id equal,
 * IoU > reg_nms_threshold, |score diff| < reg_score_diff_threshold), judged on
 * the board. Every predicted box is also printed so the log can be re-checked
 * on a PC.
 *
 * -n <loops>: performance mode. The first image of the json is read once and
 * inference (VPSS preprocess + TPU + postprocess) is run <loops> times; the
 * average wall-clock time is reported.
 *
 * Output files (the UART is not reliable for long runs: TX can stall until a
 * key is pressed, and printf blocks the test thread while it does), written
 * to <out> = <root>/alios_results by default (-o <dir> overrides):
 *   <out>/progress.txt   overwritten after every image: "<stem> <i>/<n>", and
 *                        "DONE" at the very end -> tells where a stalled run is
 *   <out>/<stem>.log     per-image detail (same text as the console with -e),
 *                        fsync'ed after every image
 *   <out>/<stem>.json    this run's predictions in the regression json format
 *                        {"<image>": [{"bbox":[x1,y1,x2,y2],"score":s,"class_id":c}]}
 *                        so Linux and AliOS outputs can be diffed directly
 *   <out>/summary.txt    final summary
 * The console only gets one RESULT line per json plus the summary unless -e.
 */
#include <fcntl.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "common/model_output_types.hpp"
#include "image/base_image.hpp"
#include "json.hpp"
#include "model/base_model.hpp"
#include "tdl_model_factory.hpp"

namespace {

#if defined(__CV190X__)
const char *kPlatform = "CV190X";
const char *kModelSubdir = "cv190x";
const char *kModelSuffix = "_cv190x.cvimodel";
#elif defined(__CV181X__)
const char *kPlatform = "CV181X";
const char *kModelSubdir = "cv181x";
const char *kModelSuffix = "_cv181x.cvimodel";
#elif defined(__CV180X__)
const char *kPlatform = "CV180X";
const char *kModelSubdir = "cv180x";
const char *kModelSuffix = "_cv180x.cvimodel";
#else
#error "tdl_regression: unknown platform"
#endif

const char *kDefaultRoot = "/mnt/sd/1105-wrk-p3-alios";
const char *kDatasetSubdir = "aisdk_daily_regression";

using ordered_json = nlohmann::ordered_json;

double now_ms() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

bool file_exists(const std::string &path) {
  return access(path.c_str(), F_OK) == 0;
}

/* ---- output sink: per-json log file on SD + optional console echo ---- */
struct Sink {
  int fd = -1;
  bool echo = false;  // -e: also print per-image detail on the console
} g_sink;

void sink_open(const std::string &path) {
  if (g_sink.fd >= 0) close(g_sink.fd);
  g_sink.fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (g_sink.fd < 0) printf("warning: cannot create %s\n", path.c_str());
}
void sink_close() {
  if (g_sink.fd >= 0) {
    fsync(g_sink.fd);
    close(g_sink.fd);
    g_sink.fd = -1;
  }
}
void sink_sync() {
  if (g_sink.fd >= 0) fsync(g_sink.fd);
}
// detail line: file always, console only with -e
void emit(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n < 0) return;
  if (n >= (int)sizeof(buf)) n = sizeof(buf) - 1;
  if (g_sink.fd >= 0) write(g_sink.fd, buf, n);
  if (g_sink.echo) fputs(buf, stdout);
}
// headline: file and console always
void say(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n < 0) return;
  if (n >= (int)sizeof(buf)) n = sizeof(buf) - 1;
  if (g_sink.fd >= 0) write(g_sink.fd, buf, n);
  fputs(buf, stdout);
}
// overwrite a small file (progress.txt / summary.txt) and sync it
void write_file(const std::string &path, const std::string &text) {
  int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) return;
  write(fd, text.data(), text.size());
  fsync(fd);
  close(fd);
}

/* ---- copied from tests/common/regression_utils.cpp (iou / matchObjects) ---- */
// object info: [x1, y1, x2, y2, score, class_id]
float iou(const std::vector<float> &gt_object,
          const std::vector<float> &pred_object) {
  float gt_x1 = gt_object[0], gt_y1 = gt_object[1];
  float gt_x2 = gt_object[2], gt_y2 = gt_object[3];
  float pred_x1 = pred_object[0], pred_y1 = pred_object[1];
  float pred_x2 = pred_object[2], pred_y2 = pred_object[3];
  // invalid boxes produce non-positive areas, treat as no-overlap
  if (gt_x2 <= gt_x1 || gt_y2 <= gt_y1 || pred_x2 <= pred_x1 ||
      pred_y2 <= pred_y1) {
    return 0.0f;
  }
  float area1 = (gt_x2 - gt_x1) * (gt_y2 - gt_y1);
  float area2 = (pred_x2 - pred_x1) * (pred_y2 - pred_y1);
  float inter_x1 = std::max(gt_x1, pred_x1);
  float inter_y1 = std::max(gt_y1, pred_y1);
  float inter_x2 = std::min(gt_x2, pred_x2);
  float inter_y2 = std::min(gt_y2, pred_y2);
  if (inter_x2 <= inter_x1 || inter_y2 <= inter_y1) {
    return 0.0f;
  }
  float area_inter = (inter_x2 - inter_x1) * (inter_y2 - inter_y1);
  return area_inter / (area1 + area2 - area_inter);
}

bool matchObjects(const std::vector<std::vector<float>> &gt_objects,
                  const std::vector<std::vector<float>> &pred_objects,
                  const float iout_thresh, const float score_diff_thresh) {
  std::vector<int> gt_matched(gt_objects.size(), 0);
  std::vector<int> pred_matched(pred_objects.size(), 0);

  bool is_matched = true;
  for (size_t i = 0; i < gt_objects.size(); i++) {
    const auto &gt_object = gt_objects[i];
    float max_iout = -1.0f;
    int pred_matched_idx = -1;
    for (size_t j = 0; j < pred_objects.size(); j++) {
      float iout = iou(gt_object, pred_objects[j]);
      if (iout > max_iout) {
        max_iout = iout;
        pred_matched_idx = j;
      }
    }
    if (pred_matched_idx < 0) {
      // Linux indexes pred_objects[-1] here (UB); on AliOS report it as a miss
      emit("  gt box not matched (no prediction), gtbox:[%g,%g,%g,%g], "
             "score:%g, class_id:%g\n",
             gt_object[0], gt_object[1], gt_object[2], gt_object[3],
             gt_object[4], gt_object[5]);
      is_matched = false;
      continue;
    }
    const auto &matched_dets = pred_objects[pred_matched_idx];
    float score_diff = std::abs(matched_dets[4] - gt_object[4]);
    if (gt_object[5] == matched_dets[5] && max_iout > iout_thresh &&
        score_diff < score_diff_thresh) {
      gt_matched[i] = 1;
      pred_matched[pred_matched_idx] = 1;
    } else {
      emit("  score diff: %g, gtbox:[%g,%g,%g,%g], score:%g, class_id:%g, "
             "predbox:[%g,%g,%g,%g], pred_score:%g, pred_class_id:%g iou: %g\n",
             score_diff, gt_object[0], gt_object[1], gt_object[2],
             gt_object[3], gt_object[4], gt_object[5], matched_dets[0],
             matched_dets[1], matched_dets[2], matched_dets[3],
             matched_dets[4], matched_dets[5], max_iout);
      is_matched = false;
    }
  }

  for (size_t i = 0; i < gt_objects.size(); i++) {
    if (gt_matched[i] == 0) {
      float area = (gt_objects[i][2] - gt_objects[i][0]) *
                   (gt_objects[i][3] - gt_objects[i][1]);
      if (area == 0) {
        emit("  warning, box area is 0, gtbox:[%g,%g,%g,%g], score:%g, "
               "class_id:%g\n",
               gt_objects[i][0], gt_objects[i][1], gt_objects[i][2],
               gt_objects[i][3], gt_objects[i][4], gt_objects[i][5]);
      } else if (gt_objects[i][4] <= 0.5f) {
        emit("  warning, low conf box not matched, gtbox:[%g,%g,%g,%g], "
               "score:%g, class_id:%g\n",
               gt_objects[i][0], gt_objects[i][1], gt_objects[i][2],
               gt_objects[i][3], gt_objects[i][4], gt_objects[i][5]);
      } else {
        emit("  gt box not matched, gtbox:[%g,%g,%g,%g], score:%g, "
               "class_id:%g\n",
               gt_objects[i][0], gt_objects[i][1], gt_objects[i][2],
               gt_objects[i][3], gt_objects[i][4], gt_objects[i][5]);
        is_matched = false;
      }
    }
  }
  for (size_t j = 0; j < pred_objects.size(); j++) {
    if (pred_matched[j] == 0) {
      emit("  pred box not matched, predbox:[%g,%g,%g,%g], score:%g, "
             "class_id:%g\n",
             pred_objects[j][0], pred_objects[j][1], pred_objects[j][2],
             pred_objects[j][3], pred_objects[j][4], pred_objects[j][5]);
      if (pred_objects[j][4] > 0.5f) {
        is_matched = false;
      }
    }
  }
  return is_matched;
}
/* ---- end of copy ---- */

bool collectDetections(const std::shared_ptr<ModelOutputInfo> &out,
                       std::vector<std::vector<float>> &pred_dets) {
  ModelOutputType out_type = out->getType();
  if (out_type == ModelOutputType::OBJECT_DETECTION) {
    auto obj_meta = std::static_pointer_cast<ModelBoxInfo>(out);
    for (const auto &b : obj_meta->bboxes) {
      pred_dets.push_back({b.x1, b.y1, b.x2, b.y2, b.score, float(b.class_id)});
    }
    return true;
  }
  if (out_type == ModelOutputType::OBJECT_DETECTION_WITH_LANDMARKS) {
    auto obj_meta = std::static_pointer_cast<ModelBoxLandmarkInfo>(out);
    for (const auto &b : obj_meta->box_landmarks) {
      // same as Linux: class_id is reported as 0 for landmark detectors
      pred_dets.push_back({b.x1, b.y1, b.x2, b.y2, b.score, 0.0f});
    }
    return true;
  }
  emit("  unsupported output type: %d\n", static_cast<int>(out_type));
  return false;
}

struct Options {
  std::string root = kDefaultRoot;
  std::string out;                 // result dir, default <root>/alios_results
  std::vector<std::string> jsons;  // stems or "all"
  int loops = 0;                   // > 0: performance mode
};

struct Summary {
  int jsons_total = 0, jsons_pass = 0, jsons_fail = 0, jsons_skip = 0;
  int images_total = 0, images_pass = 0, images_fail = 0;
  std::vector<std::string> failed;
  std::vector<std::string> skipped;
};

enum class JsonResult { PASS, FAIL, SKIP };

void print_usage() {
  printf("Usage:\n");
  printf("  tdl_reg <json_stem>... [-r <root>] [-n <loops>]\n");
  printf("  tdl_reg all            [-r <root>] [-n <loops>]\n");
  printf("Options:\n");
  printf("  -r <root>   data root (default %s)\n", kDefaultRoot);
  printf("              model : <root>/%s/<model_name>%s\n", kModelSubdir,
         kModelSuffix);
  printf("              json  : <root>/%s/json/<json_stem>.json\n",
         kDatasetSubdir);
  printf("              images: <root>/%s/<image_dir>/<image>\n",
         kDatasetSubdir);
  printf("  -n <loops>  performance mode: run the first image <loops> times\n");
  printf("  -o <dir>    result dir (default <root>/alios_results): progress.txt,\n");
  printf("              <stem>.log, <stem>.json, summary.txt\n");
  printf("  -e          echo per-image detail on the console too\n");
  printf("  -v          keep INFO logs (default: WARNING while running)\n");
}

JsonResult run_json(const Options &opt, const std::string &stem, Summary &sum) {
  std::string dataset_dir = opt.root + "/" + kDatasetSubdir;
  std::string json_path = dataset_dir + "/json/" + stem + ".json";

  sink_open(opt.out + "/" + stem + ".log");
  say("\n==== [%s] ====\n", stem.c_str());
  emit("json: %s\n", json_path.c_str());

  std::ifstream ifs(json_path);
  if (!ifs.good()) {
    say("SKIP %s: json not found\n", stem.c_str());
    return JsonResult::SKIP;
  }
  ordered_json js = ordered_json::parse(ifs, nullptr, false);
  ifs.close();
  if (js.is_discarded() || !js.is_object()) {
    say("FAIL %s: json parse error\n", stem.c_str());
    return JsonResult::FAIL;
  }

  std::string model_id = js.value("model_id", std::string());
  std::string model_name = js.value("model_name", std::string());
  std::string image_dir = js.value("image_dir", std::string());
  float model_score_threshold = js.value("model_score_threshold", 0.5f);
  float reg_nms_threshold = js.value("reg_nms_threshold", 0.5f);
  float reg_score_diff_threshold = js.value("reg_score_diff_threshold", 0.1f);

  std::string model_path =
      opt.root + "/" + kModelSubdir + "/" + model_name + kModelSuffix;
  emit("model_id: %s\nmodel: %s\nthreshold: %g  reg_nms: %g  reg_score_diff: %g\n",
       model_id.c_str(), model_path.c_str(), model_score_threshold,
       reg_nms_threshold, reg_score_diff_threshold);

  if (model_id.empty() || model_name.empty() || image_dir.empty()) {
    // not a detection-style regression json (clip / speech ...)
    say("SKIP %s: json lacks model_id/model_name/image_dir\n", stem.c_str());
    return JsonResult::SKIP;
  }
  if (!js.contains(kPlatform) || !js[kPlatform].is_object() ||
      js[kPlatform].empty()) {
    say("SKIP %s: json has no \"%s\" results\n", stem.c_str(), kPlatform);
    return JsonResult::SKIP;
  }
  // tdl_sdk assert()s (-> AliOS panic) when a model fails to open, so never
  // hand it a path that does not exist.
  if (!file_exists(model_path)) {
    say("SKIP %s: model file not found: %s\n", stem.c_str(),
        model_path.c_str());
    return JsonResult::SKIP;
  }
  if (modelTypeFromString(model_id) == ModelType::INVALID) {
    say("SKIP %s: unknown model_id %s\n", stem.c_str(), model_id.c_str());
    return JsonResult::SKIP;
  }

  double t0 = now_ms();
  std::shared_ptr<BaseModel> model =
      TDLModelFactory::getInstance().getModel(model_id, model_path);
  if (!model) {
    say("SKIP %s: getModel returned null (model type not built into this "
        "firmware?)\n", stem.c_str());
    return JsonResult::SKIP;
  }
  emit("model loaded in %.0f ms\n", now_ms() - t0);
  model->setModelThreshold(model_score_threshold);

  const ordered_json &results = js[kPlatform];
  JsonResult verdict = JsonResult::PASS;

  if (opt.loops > 0) {
    /* ---------------- performance ---------------- */
    auto iter = results.begin();
    std::string image_path = dataset_dir + "/" + image_dir + "/" + iter.key();
    emit("perf image: %s\n", image_path.c_str());
    std::shared_ptr<BaseImage> frame =
        ImageFactory::readImage(image_path, ImageFormat::RGB_PACKED);
    if (!frame) {
      say("FAIL %s: read image failed\n", stem.c_str());
      return JsonResult::FAIL;
    }
    std::vector<std::shared_ptr<BaseImage>> inputs{frame};
    double first = 0, total = 0, tmin = 1e9, tmax = 0;
    for (int i = 0; i < opt.loops; i++) {
      std::vector<std::shared_ptr<ModelOutputInfo>> outs;
      double a = now_ms();
      int32_t ret = model->inference(inputs, outs);
      double dt = now_ms() - a;
      if (ret != 0) {
        say("FAIL %s: inference returned %d at loop %d\n", stem.c_str(), ret, i);
        return JsonResult::FAIL;
      }
      if ((i % 10) == 9) {
        write_file(opt.out + "/progress.txt",
                   stem + " perf " + std::to_string(i + 1) + "/" +
                       std::to_string(opt.loops) + "\n");
      }
      if (i == 0) {
        first = dt;
      } else {
        total += dt;
        tmin = std::min(tmin, dt);
        tmax = std::max(tmax, dt);
      }
    }
    if (opt.loops > 1) {
      say("PERF %s: loops=%d first=%.1f ms avg=%.1f ms (min %.1f, max %.1f, "
          "over %d runs after the first)\n",
          stem.c_str(), opt.loops, first, total / (opt.loops - 1), tmin, tmax,
          opt.loops - 1);
    } else {
      say("PERF %s: loops=1 first=%.1f ms\n", stem.c_str(), first);
    }
    return JsonResult::PASS;
  }

  /* ---------------- accuracy ---------------- */
  size_t sample_num = results.size();
  int idx = 0, pass = 0, fail = 0;
  ordered_json run_results;  // this run's predictions, regression json format
  for (auto iter = results.begin(); iter != results.end(); ++iter, ++idx) {
    std::string image_path = dataset_dir + "/" + image_dir + "/" + iter.key();
    write_file(opt.out + "/progress.txt",
               stem + " " + std::to_string(idx) + "/" +
                   std::to_string(sample_num) + " " + iter.key() + "\n");
    emit("[%d/%zu] %s\n", idx, sample_num, iter.key().c_str());
    run_results[iter.key()] = ordered_json::array();

    std::shared_ptr<BaseImage> frame =
        ImageFactory::readImage(image_path, ImageFormat::RGB_PACKED);
    if (!frame) {
      emit("  FAIL: read image failed: %s\n", image_path.c_str());
      fail++;
      sink_sync();
      continue;
    }
    std::vector<std::shared_ptr<BaseImage>> inputs{frame};
    std::vector<std::shared_ptr<ModelOutputInfo>> outs;
    double a = now_ms();
    int32_t ret = model->inference(inputs, outs);
    double dt = now_ms() - a;
    if (ret != 0 || outs.size() != 1) {
      emit("  FAIL: inference ret=%d outs=%zu\n", ret, outs.size());
      fail++;
      sink_sync();
      continue;
    }

    std::vector<std::vector<float>> pred_dets, gt_dets;
    if (!collectDetections(outs[0], pred_dets)) {
      fail++;
      sink_sync();
      continue;
    }
    for (const auto &p : pred_dets) {
      emit("  pred bbox: %g %g %g %g, score: %g, class_id: %d\n", p[0], p[1],
           p[2], p[3], p[4], int(p[5]));
      ordered_json item;
      item["bbox"] = {p[0], p[1], p[2], p[3]};
      item["score"] = p[4];
      item["class_id"] = int(p[5]);
      run_results[iter.key()].push_back(item);
    }
    for (const auto &det : iter.value()) {
      if (!det.contains("bbox") || !det.contains("score") ||
          det["bbox"].size() != 4) {
        emit("  bad expected entry, skipped\n");
        continue;
      }
      gt_dets.push_back({det["bbox"][0].get<float>(), det["bbox"][1].get<float>(),
                         det["bbox"][2].get<float>(), det["bbox"][3].get<float>(),
                         det["score"].get<float>(),
                         det.value("class_id", 0.0f)});
    }
    bool ok = matchObjects(gt_dets, pred_dets, reg_nms_threshold,
                           reg_score_diff_threshold);
    emit("  %s  (gt %zu, pred %zu, %.0f ms)\n", ok ? "PASS" : "FAIL",
         gt_dets.size(), pred_dets.size(), dt);
    if (ok) pass++; else fail++;
    sink_sync();
  }
  sum.images_total += sample_num;
  sum.images_pass += pass;
  sum.images_fail += fail;
  if (fail) verdict = JsonResult::FAIL;

  // this run's predictions, same layout as the "<platform>" block of the
  // regression json, plus the inputs used
  ordered_json out_js;
  out_js["model_id"] = model_id;
  out_js["model_name"] = model_name;
  out_js["image_dir"] = image_dir;
  out_js["model_score_threshold"] = model_score_threshold;
  out_js["reg_nms_threshold"] = reg_nms_threshold;
  out_js["reg_score_diff_threshold"] = reg_score_diff_threshold;
  out_js["ALIOS_" + std::string(kPlatform)] = run_results;
  write_file(opt.out + "/" + stem + ".json", out_js.dump(2) + "\n");

  say("RESULT %s: %s  images %zu, pass %d, fail %d\n", stem.c_str(),
      verdict == JsonResult::PASS ? "PASS" : "FAIL", sample_num, pass, fail);
  return verdict;
}

std::vector<std::string> list_jsons(const std::string &root) {
  std::vector<std::string> stems;
  std::string dir = root + "/" + kDatasetSubdir + "/json";
  DIR *d = opendir(dir.c_str());
  if (!d) {
    printf("opendir failed: %s\n", dir.c_str());
    return stems;
  }
  struct dirent *e;
  while ((e = readdir(d)) != NULL) {
    std::string name = e->d_name;
    const std::string ext = ".json";
    if (name.size() > ext.size() &&
        name.compare(name.size() - ext.size(), ext.size(), ext) == 0) {
      stems.push_back(name.substr(0, name.size() - ext.size()));
    }
  }
  closedir(d);
  std::sort(stems.begin(), stems.end());
  return stems;
}

}  // namespace

extern "C" int tdl_regression_main(int argc, char *argv[]) {
  Options opt;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "-h" || a == "--help") {
      print_usage();
      return 0;
    } else if (a == "-r" && i + 1 < argc) {
      opt.root = argv[++i];
    } else if (a == "-n" && i + 1 < argc) {
      opt.loops = atoi(argv[++i]);
    } else if (a == "-o" && i + 1 < argc) {
      opt.out = argv[++i];
    } else if (a == "-e") {
      g_sink.echo = true;
    } else if (a == "-v") {
      // handled by the CLI wrapper (log level)
    } else if (!a.empty() && a[0] == '-') {
      printf("unknown option %s\n", a.c_str());
      print_usage();
      return -1;
    } else {
      opt.jsons.push_back(a);
    }
  }
  if (opt.jsons.empty()) {
    print_usage();
    return -1;
  }
  while (!opt.root.empty() && opt.root.back() == '/') opt.root.pop_back();
  if (opt.out.empty()) opt.out = opt.root + "/alios_results";
  while (!opt.out.empty() && opt.out.back() == '/') opt.out.pop_back();
  if (!file_exists(opt.out) && mkdir(opt.out.c_str(), 0755) != 0) {
    printf("cannot create result dir %s\n", opt.out.c_str());
    return -1;
  }
  write_file(opt.out + "/progress.txt", "START\n");

  std::vector<std::string> stems;
  for (const auto &j : opt.jsons) {
    if (j == "all") {
      auto all = list_jsons(opt.root);
      stems.insert(stems.end(), all.begin(), all.end());
    } else {
      std::string s = j;
      if (s.size() > 5 && s.compare(s.size() - 5, 5, ".json") == 0) {
        s = s.substr(0, s.size() - 5);
      }
      stems.push_back(s);
    }
  }
  printf("tdl_reg: root=%s platform=%s jsons=%zu mode=%s results=%s\n",
         opt.root.c_str(), kPlatform, stems.size(),
         opt.loops > 0 ? "performance" : "accuracy", opt.out.c_str());

  Summary sum;
  double t0 = now_ms();
  for (const auto &stem : stems) {
    sum.jsons_total++;
    JsonResult r = run_json(opt, stem, sum);
    sink_close();
    if (r == JsonResult::PASS) {
      sum.jsons_pass++;
    } else if (r == JsonResult::FAIL) {
      sum.jsons_fail++;
      sum.failed.push_back(stem);
    } else {
      sum.jsons_skip++;
      sum.skipped.push_back(stem);
    }
  }

  char line[256];
  std::string text;
  snprintf(line, sizeof(line), "==== tdl_reg summary (%.1f s) ====\n",
           (now_ms() - t0) / 1000.0);
  text += line;
  snprintf(line, sizeof(line), "jsons : total %d, pass %d, fail %d, skip %d\n",
           sum.jsons_total, sum.jsons_pass, sum.jsons_fail, sum.jsons_skip);
  text += line;
  if (opt.loops == 0) {
    snprintf(line, sizeof(line), "images: total %d, pass %d, fail %d\n",
             sum.images_total, sum.images_pass, sum.images_fail);
    text += line;
  }
  for (const auto &s : sum.failed) text += "  FAIL: " + s + "\n";
  for (const auto &s : sum.skipped) text += "  SKIP: " + s + "\n";
  write_file(opt.out + "/summary.txt", text);
  write_file(opt.out + "/progress.txt", "DONE\n");
  printf("\n%s", text.c_str());
  return sum.jsons_fail == 0 ? 0 : -1;
}
