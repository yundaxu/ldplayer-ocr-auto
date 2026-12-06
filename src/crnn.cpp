// crnn.cpp — CTC 解码实现
#include "crnn.h"

void ctc_decode(const float* pred, int T, int C, const std::vector<std::string>& chars,
                std::string& text, float& score) {
    text.clear();
    score = 0.0f;
    int last = -1;
    float sum = 0;
    int count = 0;
    for (int t = 0; t < T; t++) {
        const float* row = pred + (size_t)t * C;
        int best = 0;
        for (int c = 1; c < C; c++) {
            if (row[c] > row[best]) best = c;
        }
        if (best == last) continue;  // 连续重复去重
        last = best;
        if (best == 0) continue;  // blank
        if (best < 0 || best >= (int)chars.size()) continue;
        text += chars[best];
        sum += row[best];
        count++;
    }
    if (count > 0) score = sum / count;
}
