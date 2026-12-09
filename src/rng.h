#pragma once

#include <cmath>
#include <cstdint>

// Stateless random numbers.
// A hash function turns (pixel, sample index, dimension, seed) into a number
// that looks random. Nothing is stored between calls, so any thread can
// compute any sample of any pixel in any order. That is what lets the viewer
// add one more sample per pixel every frame, and keeps images identical for
// any number of threads.

// Integer hash "lowbias32" by Chris Wellons (public domain): every input bit
// changes about half of the output bits.
inline std::uint32_t hash32(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline std::uint32_t hash4(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    return hash32(a ^ hash32(b ^ hash32(c ^ hash32(d))));
}

// Uniform float in [0, 1): top 24 bits of the hash divided by 2^24.
inline float random01(std::uint32_t pixel, std::uint32_t sample, std::uint32_t dim, std::uint32_t seed) {
    return float(hash4(pixel, sample, dim, seed) >> 8) * (1.0f / 16777216.0f);
}

// Each random quantity of a sample uses its own "dimension" numbers,
// so the pixel position, light point and lens point are independent.
enum Dim : std::uint32_t {
    kDimPixel = 0,  // uses 0..3 (two jitters + two permutation constants)
    kDimLight = 4,  // uses 4..7
    kDimLens = 8,   // uses 8..11
};

// Point in [0,1)^2 for sample `i` of `n` (n = k*k with k a power of two).
//
// Random sampler (stratified = false): both coordinates are independent random numbers.
//
// Stratified sampler (extension): the square is cut into a k x k grid of
// cells. Sample i goes to cell perm(i) and to a random point inside that cell.
// perm(i) = (a*i + b) mod n with a odd is a permutation of 0..n-1 because n is
// a power of two, so after all n samples every cell has been used exactly once.
// a and b are random for each pixel and each dimension: the cells are shuffled
// per pixel, and the pixel grid is not lined up with the light grid.
inline void sample_2d(bool stratified, std::uint32_t pixel, std::uint32_t i, std::uint32_t n,
                      std::uint32_t dim, std::uint32_t seed, float& u, float& v) {
    float ju = random01(pixel, i, dim, seed);
    float jv = random01(pixel, i, dim + 1, seed);
    if (!stratified || n <= 1) {
        u = ju;
        v = jv;
        return;
    }
    std::uint32_t k = std::uint32_t(std::lround(std::sqrt(double(n))));
    if (k * k != n || (n & (n - 1)) != 0) {  // n must be a power of 4; callers check this
        u = ju;
        v = jv;
        return;
    }
    std::uint32_t a = (hash4(pixel, 0, dim + 2, seed) | 1u) & (n - 1);  // odd, < n
    std::uint32_t b = hash4(pixel, 0, dim + 3, seed) & (n - 1);
    std::uint32_t cell = (a * i + b) & (n - 1);                         // mod n
    u = (float(cell % k) + ju) / float(k);
    v = (float(cell / k) + jv) / float(k);
}
