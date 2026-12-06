#pragma once
// crnn.h — CTC 贪心解码
#include <string>
#include <vector>

// pred: T*C 概率矩阵; chars: 索引->字符, chars[0] 为 blank
// 解码: 每步 argmax -> 连续重复去重 -> 去 blank -> 拼接
// score: 保留位置概率均值（无保留位置时为 0）
void ctc_decode(const float* pred, int T, int C, const std::vector<std::string>& chars,
                std::string& text, float& score);
