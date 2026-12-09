#include "image.h"

#include <algorithm>
#include <cmath>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

Vec3 to_display(const Vec3& c) {
    auto encode = [](float v) { return std::pow(std::clamp(v, 0.0f, 1.0f), 1.0f / 2.2f); };
    return {encode(c.x), encode(c.y), encode(c.z)};
}

std::vector<std::uint8_t> to_rgb8(const Image& img) {
    std::vector<std::uint8_t> bytes(img.pixels.size() * 3);
    for (std::size_t i = 0; i < img.pixels.size(); ++i) {
        Vec3 d = to_display(img.pixels[i]);
        bytes[3 * i + 0] = std::uint8_t(d.x * 255.0f + 0.5f);
        bytes[3 * i + 1] = std::uint8_t(d.y * 255.0f + 0.5f);
        bytes[3 * i + 2] = std::uint8_t(d.z * 255.0f + 0.5f);
    }
    return bytes;
}

bool save_png(const Image& img, const std::string& path) {
    std::vector<std::uint8_t> bytes = to_rgb8(img);
    return stbi_write_png(path.c_str(), img.width, img.height, 3, bytes.data(), img.width * 3) != 0;
}

double rmse(const Image& a, const Image& b, const std::vector<std::uint8_t>* mask) {
    double sum = 0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < a.pixels.size(); ++i) {
        if (mask && !(*mask)[i]) continue;
        Vec3 d = to_display(a.pixels[i]) - to_display(b.pixels[i]);
        sum += double(dot(d, d));
        count += 3;
    }
    return count > 0 ? std::sqrt(sum / double(count)) : -1.0;
}
