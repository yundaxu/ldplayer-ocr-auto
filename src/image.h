#pragma once
// image.h — PNG 解码与缩放（stb 封装）
#include <cstddef>
#include <vector>

struct Image {
    int w;
    int h;
    std::vector<unsigned char> rgb;  // w*h*3, R-G-B
    bool valid() const { return w > 0 && h > 0 && (int)rgb.size() == w * h * 3; }
};

// 解码 PNG 字节流为 24 位 RGB
Image decode_png(const unsigned char* data, size_t len);

// 双线性缩放（RGB）
Image resize_image(const Image& src, int dst_w, int dst_h);

// 转为 CHW float32，归一化 (x/255 - mean)/std（PP-OCR 三通道同参数）
std::vector<float> to_chw_normalized(const Image& img, float mean, float stdv);

// 裁剪矩形区域（越界自动夹紧）
Image crop_image(const Image& src, int x1, int y1, int x2, int y2);
