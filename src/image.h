#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "vec3.h"

// Linear RGB image (values can exceed 1 before display).
struct Image {
    int width = 0, height = 0;
    std::vector<Vec3> pixels;

    Image(int w, int h) : width(w), height(h), pixels(std::size_t(w) * h) {}
};

// Linear colour -> display value in [0, 1]: clamp, then gamma 1/2.2,
// because monitors expect gamma-encoded values.
Vec3 to_display(const Vec3& c);

// 8-bit RGB bytes, row by row from the top; used for PNG files and the OpenGL texture.
std::vector<std::uint8_t> to_rgb8(const Image& img);

bool save_png(const Image& img, const std::string& path);

// Root-mean-square error between the display values of two images of the same
// size, over all three channels. If mask is given, only pixels where mask[i]
// is non-zero count. Returns -1 if no pixel counts.
double rmse(const Image& a, const Image& b, const std::vector<std::uint8_t>* mask = nullptr);
