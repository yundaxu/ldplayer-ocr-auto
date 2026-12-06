// image.cpp — stb_image / stb_image_resize2 封装
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_resize2.h"

#include "image.h"

Image decode_png(const unsigned char* data, size_t len) {
    Image img;
    img.w = 0;
    img.h = 0;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 3);
    if (!px) return img;
    img.w = w;
    img.h = h;
    img.rgb.assign(px, px + (size_t)w * h * 3);
    stbi_image_free(px);
    return img;
}

Image resize_image(const Image& src, int dst_w, int dst_h) {
    Image out;
    out.w = dst_w;
    out.h = dst_h;
    out.rgb.resize((size_t)dst_w * dst_h * 3);
    if (!src.valid()) return out;
    stbir_resize_uint8_linear(src.rgb.data(), src.w, src.h, src.w * 3, out.rgb.data(),
                              dst_w, dst_h, dst_w * 3, STBIR_RGB);
    return out;
}

std::vector<float> to_chw_normalized(const Image& img, float mean, float stdv) {
    std::vector<float> out((size_t)img.w * img.h * 3);
    const unsigned char* p = img.rgb.data();
    size_t plane = (size_t)img.w * img.h;
    for (int c = 0; c < 3; c++) {
        float* dst = &out[0] + c * plane;
        for (int i = 0; i < img.w * img.h; i++) {
            dst[i] = ((float)p[i * 3 + c] / 255.0f - mean) / stdv;
        }
    }
    return out;
}

Image crop_image(const Image& src, int x1, int y1, int x2, int y2) {
    Image out;
    out.w = 0;
    out.h = 0;
    if (!src.valid()) return out;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > src.w) x2 = src.w;
    if (y2 > src.h) y2 = src.h;
    if (x2 <= x1 || y2 <= y1) return out;
    out.w = x2 - x1;
    out.h = y2 - y1;
    out.rgb.resize((size_t)out.w * out.h * 3);
    for (int y = 0; y < out.h; y++) {
        const unsigned char* srow = &src.rgb[((size_t)(y + y1) * src.w + x1) * 3];
        unsigned char* drow = &out.rgb[(size_t)y * out.w * 3];
        for (int x = 0; x < out.w; x++) {
            drow[x * 3] = srow[x * 3];
            drow[x * 3 + 1] = srow[x * 3 + 1];
            drow[x * 3 + 2] = srow[x * 3 + 2];
        }
    }
    return out;
}
