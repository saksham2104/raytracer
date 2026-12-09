#pragma once

#include <cstdint>
#include <vector>

#include "camera.h"
#include "image.h"
#include "scene.h"

enum class Sampler { Random, Stratified };

struct RenderSettings {
    int width = 640;
    int height = 480;
    int samples = 64;                    // N, samples per pixel (a power of 4 for stratified)
    Sampler sampler = Sampler::Stratified;
    int max_depth = 5;                   // recursion limit for mirror and glass rays
    std::uint32_t seed = 1;
    int threads = 0;                     // 0 = all hardware threads
};

// True if n is 1, 4, 16, 64, ... (needed for a k x k stratified grid with k a power of two).
bool is_power_of_four(int n);

// Progressive renderer: keeps a running sum per pixel, so samples can be added
// a few at a time (the viewer) or all at once (--render and the experiment).
class Renderer {
public:
    // Clears the sums and starts again with these settings.
    void reset(const RenderSettings& settings);

    // Adds samples number [done, done + count) to every pixel.
    void add_samples(const Scene& scene, const Camera& camera, int count);

    int samples_done() const { return done_; }
    bool finished() const { return done_ >= settings_.samples; }
    const RenderSettings& settings() const { return settings_; }

    // Average colour of each pixel so far (linear, not gamma corrected).
    Image image() const;

    // Average light visibility at each pixel's first hit, in [0, 1];
    // -1 where the pixel shows no diffuse surface. 0 < v < 1 means penumbra.
    std::vector<float> visibility() const;

private:
    RenderSettings settings_;
    std::vector<Vec3> color_sum_;
    std::vector<float> vis_sum_;
    std::vector<int> vis_count_;
    int done_ = 0;
};

// Renders all settings.samples samples per pixel. Writes the wall-clock time
// in seconds to *seconds if it is not null.
Image render_image(const Scene& scene, const Camera& camera, const RenderSettings& settings,
                   double* seconds = nullptr, std::vector<float>* visibility = nullptr);
