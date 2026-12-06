// dbnet.cpp — DB 后处理实现
#include "dbnet.h"

#include <cstring>
#include <deque>

namespace {

// 3x3 膨胀（1 次约等于 2x2 核效果，对连通域影响可忽略）
void dilate_mask(const unsigned char* src, unsigned char* dst, int w, int h) {
    memcpy(dst, src, (size_t)w * h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (src[(size_t)y * w + x]) continue;
            bool hit = false;
            for (int dy = -1; dy <= 1 && !hit; dy++) {
                for (int dx = -1; dx <= 1 && !hit; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    if (src[(size_t)ny * w + nx]) hit = true;
                }
            }
            if (hit) dst[(size_t)y * w + x] = 1;
        }
    }
}

}  // namespace

std::vector<TextBox> det_boxes(const float* pred, int w, int h, float thresh,
                               float box_thresh) {
    std::vector<TextBox> out;
    if (w <= 0 || h <= 0) return out;

    std::vector<unsigned char> mask((size_t)w * h), dila((size_t)w * h);
    for (int i = 0; i < w * h; i++) mask[i] = pred[i] > thresh ? 1 : 0;
    dilate_mask(mask.data(), dila.data(), w, h);

    std::vector<unsigned char> visited((size_t)w * h, 0);
    std::deque<int> queue;
    const int dx8[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    const int dy8[8] = {-1, -1, -1, 0, 0, 1, 1, 1};

    for (int sy = 0; sy < h; sy++) {
        for (int sx = 0; sx < w; sx++) {
            int seed = sy * w + sx;
            if (!dila[seed] || visited[seed]) continue;
            int minx = sx, maxx = sx, miny = sy, maxy = sy;
            float sum = 0;
            int count = 0;
            queue.push_back(seed);
            visited[seed] = 1;
            while (!queue.empty()) {
                int idx = queue.front();
                queue.pop_front();
                int cx = idx % w, cy = idx / w;
                if (cx < minx) minx = cx;
                if (cx > maxx) maxx = cx;
                if (cy < miny) miny = cy;
                if (cy > maxy) maxy = cy;
                sum += pred[idx];
                count++;
                for (int k = 0; k < 8; k++) {
                    int nx = cx + dx8[k], ny = cy + dy8[k];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    int nidx = ny * w + nx;
                    if (dila[nidx] && !visited[nidx]) {
                        visited[nidx] = 1;
                        queue.push_back(nidx);
                    }
                }
            }
            TextBox box;
            box.x1 = minx;
            box.y1 = miny;
            box.x2 = maxx;
            box.y2 = maxy;
            box.score = count > 0 ? sum / count : 0.0f;
            // min_size=3 过滤
            if (box.x2 - box.x1 + 1 < 3 || box.y2 - box.y1 + 1 < 3) continue;
            if (box.score < box_thresh) continue;
            out.push_back(box);
            if (out.size() >= 1000) return out;  // max_candidates
        }
    }
    return out;
}
