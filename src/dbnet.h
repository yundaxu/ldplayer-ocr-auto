#pragma once
// dbnet.h — DB 检测后处理（纯 C++11，无 OpenCV）
#include <vector>

struct TextBox {
    int x1, y1, x2, y2;  // 轴对齐外接矩形（含边界）
    float score;         // 框内概率均值
};

// pred: w*h 概率图（模型已含 sigmoid）
// 流程: 0.3 二值化 -> 2x2 膨胀 -> 8 连通域 -> 外接矩形 -> box score 过滤
std::vector<TextBox> det_boxes(const float* pred, int w, int h, float thresh,
                               float box_thresh);
