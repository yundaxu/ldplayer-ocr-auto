// ocr.cpp — ONNX Runtime C API 实现 PP-OCRv4 推理
// 算法参数与 rapidocr_onnxruntime 1.4.4 保持一致（docs/rapidocr-ref/）
#include "ocr.h"

#include <onnxruntime_c_api.h>

#include <cmath>
#include <cstring>

#include "crnn.h"
#include "dbnet.h"
#include "image.h"
#include "log.h"
#include "util.h"

namespace {

const OrtApi* ort_api() {
    static const OrtApi* api = NULL;
    if (!api) {
        const OrtApiBase* base = OrtGetApiBase();
        if (base) api = base->GetApi(ORT_API_VERSION);
    }
    return api;
}

std::string ort_err(OrtStatus* st) {
    std::string msg;
    if (st) {
        const char* m = ort_api()->GetErrorMessage(st);
        if (m) msg = m;
        ort_api()->ReleaseStatus(st);
    }
    return msg.empty() ? "unknown ORT error" : msg;
}

}  // namespace

struct OcrEngine::Impl {
    const OrtApi* ort;
    OrtEnv* env;
    OrtSession* det;
    OrtSession* rec;
    OrtAllocator* alloc;
    OrtMemoryInfo* meminfo;
    std::string det_in, det_out, rec_in, rec_out;

    Impl() : ort(NULL), env(NULL), det(NULL), rec(NULL), alloc(NULL), meminfo(NULL) {}
    ~Impl() {
        // 释放顺序: 会话 -> 内存信息 -> 环境
        // 注意: GetAllocatorWithDefaultOptions 返回的是 ORT 全局默认分配器，
        // 官方示例不释放它（释放会损坏堆），进程退出时由 ORT 自行清理。
        if (rec) ort->ReleaseSession(rec);
        if (det) ort->ReleaseSession(det);
        if (meminfo) ort->ReleaseMemoryInfo(meminfo);
        if (env) ort->ReleaseEnv(env);
    }
};

OcrEngine::OcrEngine() : _impl(new Impl()), _loaded(false) {}

OcrEngine::~OcrEngine() { delete _impl; }

static bool make_session(OcrEngine::Impl* im, const std::wstring& path, OrtSession** out,
                         std::string& in_name, std::string& out_name, std::string& err) {
    OrtSessionOptions* opts = NULL;
    if (im->ort->CreateSessionOptions(&opts) != NULL) {
        err = "CreateSessionOptions failed";
        return false;
    }
    im->ort->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_BASIC);
    OrtSession* sess = NULL;
    OrtStatus* st = im->ort->CreateSession(im->env, path.c_str(), opts, &sess);
    im->ort->ReleaseSessionOptions(opts);
    if (st != NULL) {
        err = "加载模型失败: " + util::wide_to_utf8(path) + " — " + ort_err(st);
        return false;
    }
    char* name = NULL;
    st = im->ort->SessionGetInputName(sess, 0, im->alloc, &name);
    if (st != NULL) {
        err = ort_err(st);
        im->ort->ReleaseSession(sess);
        return false;
    }
    in_name = name;
    im->ort->AllocatorFree(im->alloc, name);
    st = im->ort->SessionGetOutputName(sess, 0, im->alloc, &name);
    if (st != NULL) {
        err = ort_err(st);
        im->ort->ReleaseSession(sess);
        return false;
    }
    out_name = name;
    im->ort->AllocatorFree(im->alloc, name);
    *out = sess;
    return true;
}

bool OcrEngine::load(const std::wstring& det_model, const std::wstring& rec_model,
                     std::string& err) {
    Impl* im = _impl;
    im->ort = ort_api();
    if (!im->ort) {
        err = "ONNX Runtime 初始化失败";
        return false;
    }
    if (im->env == NULL) {
        OrtStatus* st = im->ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "ocr", &im->env);
        if (st != NULL) {
            err = "CreateEnv 失败: " + ort_err(st);
            return false;
        }
        st = im->ort->GetAllocatorWithDefaultOptions(&im->alloc);
        if (st != NULL) {
            err = "GetAllocator 失败: " + ort_err(st);
            return false;
        }
        st = im->ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &im->meminfo);
        if (st != NULL) {
            err = "CreateCpuMemoryInfo 失败: " + ort_err(st);
            return false;
        }
    }
    if (!make_session(im, det_model, &im->det, im->det_in, im->det_out, err)) return false;
    if (!make_session(im, rec_model, &im->rec, im->rec_in, im->rec_out, err)) return false;

    // 从 rec 模型元数据读取中文字典
    OrtModelMetadata* meta = NULL;
    OrtStatus* st = im->ort->SessionGetModelMetadata(im->rec, &meta);
    if (st != NULL) {
        err = "读取模型元数据失败: " + ort_err(st);
        return false;
    }
    char* chars_str = NULL;
    st = im->ort->ModelMetadataLookupCustomMetadataMap(meta, im->alloc, "character", &chars_str);
    im->ort->ReleaseModelMetadata(meta);
    if (st != NULL) {
        err = "模型缺少 character 字典元数据: " + ort_err(st);
        return false;
    }
    if (chars_str == NULL) {
        err = "模型缺少 character 字典元数据";
        return false;
    }
    std::string content = chars_str;
    im->ort->AllocatorFree(im->alloc, chars_str);
    _chars.clear();
    _chars.push_back("<blank>");  // CTC blank，索引 0
    std::vector<std::string> lines = util::split(content, '\n');
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        if (!line.empty() && line[line.size() - 1] == '\r') line.resize(line.size() - 1);
        if (!line.empty()) _chars.push_back(line);
    }
    // rapidocr CTCLabelDecode 在末尾补一个空格 token，与模型输出类数对齐
    _chars.push_back(" ");
    _loaded = true;
    logger::info("OCR 模型加载成功: det=%s rec=%s 字典=%d 字",
                 util::wide_to_utf8(det_model).c_str(),
                 util::wide_to_utf8(rec_model).c_str(), (int)_chars.size());
    return true;
}

bool OcrEngine::set_chars_file(const std::wstring& path, std::string& err) {
    std::string data;
    if (!util::read_file(path, data)) {
        err = "读取字典文件失败: " + util::wide_to_utf8(path);
        return false;
    }
    std::vector<std::string> lines = util::split(data, '\n');
    std::vector<std::string> chars;
    chars.push_back("<blank>");
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        if (!line.empty() && line[line.size() - 1] == '\r') line.resize(line.size() - 1);
        if (!line.empty()) chars.push_back(line);
    }
    if (chars.size() < 2) {
        err = "字典文件为空";
        return false;
    }
    _chars = chars;
    return true;
}

// 运行单输入单输出浮点模型
static bool run_model(OcrEngine::Impl* im, OrtSession* sess, const std::string& in_name,
                      const std::string& out_name, const std::vector<float>& input,
                      const int64_t* shape, size_t ndim, std::vector<float>& output,
                      std::vector<int64_t>& out_shape, std::string& err) {
    OrtValue* in_val = NULL;
    OrtStatus* st = im->ort->CreateTensorWithDataAsOrtValue(
        im->meminfo, (void*)input.data(), input.size() * sizeof(float), shape, ndim,
        ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in_val);
    if (st != NULL) {
        err = "CreateTensor 失败: " + ort_err(st);
        return false;
    }
    const char* in_names[1] = {in_name.c_str()};
    const char* out_names[1] = {out_name.c_str()};
    OrtValue* out_val = NULL;
    st = im->ort->Run(sess, NULL, in_names, (const OrtValue* const*)&in_val, 1, out_names, 1,
                      &out_val);
    im->ort->ReleaseValue(in_val);
    if (st != NULL) {
        err = "推理失败: " + ort_err(st);
        return false;
    }
    OrtTensorTypeAndShapeInfo* info = NULL;
    st = im->ort->GetTensorTypeAndShape(out_val, &info);
    if (st != NULL) {
        err = ort_err(st);
        im->ort->ReleaseValue(out_val);
        return false;
    }
    size_t nd = 0;
    im->ort->GetDimensionsCount(info, &nd);
    out_shape.assign(nd, 0);
    im->ort->GetDimensions(info, out_shape.data(), nd);
    size_t count = 0;
    im->ort->GetTensorShapeElementCount(info, &count);
    im->ort->ReleaseTensorTypeAndShapeInfo(info);
    float* data = NULL;
    st = im->ort->GetTensorMutableData(out_val, (void**)&data);
    if (st != NULL || data == NULL) {
        err = st ? ort_err(st) : "输出为空";
        im->ort->ReleaseValue(out_val);
        return false;
    }
    output.assign(data, data + count);
    im->ort->ReleaseValue(out_val);
    return true;
}

std::vector<OcrResult> OcrEngine::readtext(const unsigned char* png, size_t len) {
    std::vector<OcrResult> results;
    if (!_loaded) return results;
    Impl* im = _impl;

    Image img = decode_png(png, len);
    if (!img.valid()) {
        logger::error("截图解码失败");
        return results;
    }

    // ---- det 预处理: limit_type=min, limit_side_len=736, 32 倍数 ----
    int rw = img.w, rh = img.h;
    {
        int mn = img.w < img.h ? img.w : img.h;
        float ratio = 1.0f;
        if (mn < 736) ratio = 736.0f / mn;
        rw = (int)(std::floor(img.w * ratio / 32.0f + 0.5f) * 32);
        rh = (int)(std::floor(img.h * ratio / 32.0f + 0.5f) * 32);
        if (rw < 32) rw = 32;
        if (rh < 32) rh = 32;
    }
    Image det_img = (rw == img.w && rh == img.h) ? img : resize_image(img, rw, rh);
    std::vector<float> det_in = to_chw_normalized(det_img, 0.5f, 0.5f);

    std::string err;
    std::vector<float> det_out;
    std::vector<int64_t> det_shape;
    int64_t det_dims[4] = {1, 3, rh, rw};
    if (!run_model(im, im->det, im->det_in, im->det_out, det_in, det_dims, 4, det_out,
                   det_shape, err)) {
        logger::error("%s", err.c_str());
        return results;
    }
    if (det_shape.size() < 4) return results;
    int det_h = (int)det_shape[2], det_w = (int)det_shape[3];
    if ((size_t)det_h * det_w != det_out.size()) return results;

    std::vector<TextBox> boxes = det_boxes(det_out.data(), det_w, det_h, 0.3f, 0.5f);
    float sx = (float)img.w / det_w;
    float sy = (float)img.h / det_h;

    for (size_t b = 0; b < boxes.size(); b++) {
        TextBox tb = boxes[b];
        int x1 = (int)(tb.x1 * sx), y1 = (int)(tb.y1 * sy);
        int x2 = (int)((tb.x2 + 1) * sx), y2 = (int)((tb.y2 + 1) * sy);
        if (x2 <= x1 || y2 <= y1) continue;
        // 最小高度过滤（屏幕小字约 25px+，12px 以下基本是噪声）
        if (y2 - y1 < 12) continue;

        // unclip 近似: 外扩 d = w*h*ratio/(2*(w+h))，避免裁剪切断字形
        {
            int bw = x2 - x1, bh = y2 - y1;
            int d = (int)((float)bw * bh * 1.6f / (2.0f * (bw + bh)) + 2.0f);
            x1 -= d;
            y1 -= d;
            x2 += d;
            y2 += d;
            if (x1 < 0) x1 = 0;
            if (y1 < 0) y1 = 0;
            if (x2 > img.w) x2 = img.w;
            if (y2 > img.h) y2 = img.h;
        }

        Image crop = crop_image(img, x1, y1, x2, y2);
        if (!crop.valid()) continue;

        // ---- rec 预处理: 高 48，宽 ceil(48*w/h) 上限 320，右补零 ----
        float wh = (float)crop.w / crop.h;
        float max_wh_ratio = 320.0f / 48.0f;
        if (wh > max_wh_ratio) max_wh_ratio = wh;
        int img_w = (int)(48 * max_wh_ratio);
        int resized_w = (int)std::ceil(48 * wh);
        if (resized_w > img_w) resized_w = img_w;
        if (resized_w < 4) continue;

        Image rec_img = (resized_w == crop.w && crop.h == 48)
                            ? crop
                            : resize_image(crop, resized_w, 48);
        if (!rec_img.valid()) continue;
        std::vector<float> chw = to_chw_normalized(rec_img, 0.5f, 0.5f);
        // 右侧补零: 参考实现补的是归一化后的 0 (即 -1.0)，不是原始 0
        std::vector<float> rec_in((size_t)3 * 48 * img_w, -1.0f);
        {
            size_t plane = (size_t)rec_img.w * 48;
            for (int c = 0; c < 3; c++) {
                for (int y = 0; y < rec_img.h; y++) {
                    memcpy(&rec_in[(size_t)c * 48 * img_w + (size_t)y * img_w],
                           &chw[(size_t)c * plane + (size_t)y * rec_img.w],
                           (size_t)rec_img.w * sizeof(float));
                }
            }
        }

        std::vector<float> rec_out;
        std::vector<int64_t> rec_shape;
        int64_t rec_dims[4] = {1, 3, 48, img_w};
        if (!run_model(im, im->rec, im->rec_in, im->rec_out, rec_in, rec_dims, 4, rec_out,
                       rec_shape, err)) {
            logger::error("%s", err.c_str());
            continue;
        }
        if (rec_shape.size() < 3) continue;
        int T = (int)rec_shape[1], C = (int)rec_shape[2];
        if ((size_t)T * C != rec_out.size()) continue;

        std::string text;
        float score = 0;
        ctc_decode(rec_out.data(), T, C, _chars, text, score);
        if (text.empty() || score < 0.5f) continue;

        OcrResult r;
        r.text = text;
        r.x1 = x1;
        r.y1 = y1;
        r.x2 = x2;
        r.y2 = y2;
        r.x = (x1 + x2) / 2;
        r.y = (y1 + y2) / 2;
        r.confidence = score;
        results.push_back(r);
    }
    // 按置信度降序
    for (size_t i = 0; i < results.size(); i++) {
        for (size_t j = i + 1; j < results.size(); j++) {
            if (results[j].confidence > results[i].confidence) {
                OcrResult tmp = results[i];
                results[i] = results[j];
                results[j] = tmp;
            }
        }
    }
    logger::info("OCR 识别到 %d 个文本区域", (int)results.size());
    return results;
}

bool OcrEngine::find(const std::string& target, const unsigned char* png, size_t len,
                     int rx1, int ry1, int rx2, int ry2, OcrResult& out) {
    std::vector<OcrResult> results = readtext(png, len);
    std::string target_lower = util::to_lower(util::trim(target));
    const OcrResult* best = NULL;
    for (size_t i = 0; i < results.size(); i++) {
        const OcrResult& r = results[i];
        if (r.x < rx1 || r.x > rx2 || r.y < ry1 || r.y > ry2) continue;
        std::string text_lower = util::to_lower(r.text);
        if (text_lower.find(target_lower) != std::string::npos ||
            target_lower.find(text_lower) != std::string::npos) {
            if (best == NULL || r.confidence > best->confidence) best = &r;
        }
    }
    if (best) {
        logger::info("OCR 命中 '%s' -> '%s' 位于 (%d,%d) 置信度 %.3f", target.c_str(),
                     best->text.c_str(), best->x, best->y, best->confidence);
        out = *best;
        return true;
    }
    logger::info("OCR 未找到 '%s'", target.c_str());
    return false;
}
