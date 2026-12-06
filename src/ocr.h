#pragma once
// ocr.h — PP-OCRv4 文字识别引擎（ONNX Runtime C API）
#include <string>
#include <vector>

struct OcrResult {
    std::string text;
    int x, y;  // 中心点
    int x1, y1, x2, y2;
    float confidence;
};

class OcrEngine {
public:
    struct Impl;
    OcrEngine();
    ~OcrEngine();
    // 加载 det/rec 模型；失败返回 false 并填充 err（UTF-8）
    bool load(const std::wstring& det_model, const std::wstring& rec_model, std::string& err);
    bool loaded() const { return _loaded; }

    // 识别 PNG 截图中所有文字
    std::vector<OcrResult> readtext(const unsigned char* png, size_t len);
    // 在 ROI（含边界）内查找目标文字，语义与原 easyocr 版一致：
    // 框中心在 ROI 内 -> 双向子串匹配(ASCII 不区分大小写) -> 置信度最高
    // 命中返回 true 并填充 out
    bool find(const std::string& target, const unsigned char* png, size_t len,
              int rx1, int ry1, int rx2, int ry2, OcrResult& out);
    size_t char_count() const { return _chars.size(); }
    // 从 UTF-8 文件读取字典（每行一个字符，索引 0 为 blank），覆盖模型内嵌字典
    bool set_chars_file(const std::wstring& path, std::string& err);

private:
    Impl* _impl;
    bool _loaded;
    std::vector<std::string> _chars;
};
