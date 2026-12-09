#include "renderer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

#include "rng.h"
#include "tracer.h"

namespace {

// Runs body(row) for every row, spread over worker threads that each take the
// next unfinished row from a shared counter.
template <typename Body>
void parallel_rows(int rows, int threads, const Body& body) {
    int n = threads > 0 ? threads : std::max(1, int(std::thread::hardware_concurrency()));
    std::atomic<int> next{0};
    auto worker = [&] {
        for (int y = next++; y < rows; y = next++) body(y);
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < n; ++i) pool.emplace_back(worker);
    for (std::thread& t : pool) t.join();
}

}  // namespace

bool is_power_of_four(int n) {
    while (n > 1 && n % 4 == 0) n /= 4;
    return n == 1;
}

void Renderer::reset(const RenderSettings& settings) {
    settings_ = settings;
    std::size_t n = std::size_t(settings.width) * settings.height;
    color_sum_.assign(n, Vec3{});
    vis_sum_.assign(n, 0.0f);
    vis_count_.assign(n, 0);
    done_ = 0;
}

void Renderer::add_samples(const Scene& scene, const Camera& camera, int count) {
    const RenderSettings& s = settings_;
    int first = done_;
    int last = std::min(s.samples, done_ + count);
    bool stratified = s.sampler == Sampler::Stratified;
    std::uint32_t n = std::uint32_t(s.samples);

    parallel_rows(s.height, s.threads, [&](int y) {
        for (int x = 0; x < s.width; ++x) {
            std::uint32_t pixel = std::uint32_t(y * s.width + x);
            for (int i = first; i < last; ++i) {
                // Paper's key idea: each sample takes ONE value in every
                // dimension (pixel position, lens point, light point). The
                // dimensions are paired, not nested, so N samples = N rays.
                float jx, jy, lu, lv, light_u, light_v;
                sample_2d(stratified, pixel, i, n, kDimPixel, s.seed, jx, jy);
                sample_2d(stratified, pixel, i, n, kDimLens, s.seed, lu, lv);
                sample_2d(stratified, pixel, i, n, kDimLight, s.seed, light_u, light_v);

                Ray ray = camera.make_ray(float(x) + jx, float(y) + jy, s.width, s.height, lu, lv);
                TraceResult r = trace(scene, ray, light_u, light_v, s.max_depth);
                color_sum_[pixel] += r.color;
                if (r.visibility >= 0) {
                    vis_sum_[pixel] += r.visibility;
                    vis_count_[pixel] += 1;
                }
            }
        }
    });
    done_ = last;
}

Image Renderer::image() const {
    Image img(settings_.width, settings_.height);
    float inv = done_ > 0 ? 1.0f / float(done_) : 0.0f;
    for (std::size_t i = 0; i < color_sum_.size(); ++i) img.pixels[i] = color_sum_[i] * inv;
    return img;
}

std::vector<float> Renderer::visibility() const {
    std::vector<float> v(vis_sum_.size(), -1.0f);
    for (std::size_t i = 0; i < v.size(); ++i)
        if (vis_count_[i] > 0) v[i] = vis_sum_[i] / float(vis_count_[i]);
    return v;
}

Image render_image(const Scene& scene, const Camera& camera, const RenderSettings& settings,
                   double* seconds, std::vector<float>* visibility) {
    auto start = std::chrono::steady_clock::now();
    Renderer renderer;
    renderer.reset(settings);
    renderer.add_samples(scene, camera, settings.samples);
    if (seconds)
        *seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (visibility) *visibility = renderer.visibility();
    return renderer.image();
}
