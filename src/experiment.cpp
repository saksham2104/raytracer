#include "experiment.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {

// Experiment setup (proposal section 5). Edit these to change the experiment.
constexpr int kWidth = 320;
constexpr int kHeight = 240;
constexpr int kReferenceSamples = 4096;
constexpr std::uint32_t kReferenceSeed = 777;  // differs from the test seed, so the
                                               // reference noise is independent
constexpr int kRepeats = 3;                    // timings per run; the median is reported
const int kSampleCounts[] = {1, 4, 16, 64, 256};

// A pixel is in the penumbra if the reference sees between 2% and 98% of the light.
constexpr float kPenumbraLow = 0.02f;
constexpr float kPenumbraHigh = 0.98f;

const char* name_of(Sampler s) { return s == Sampler::Random ? "random" : "stratified"; }

}  // namespace

int run_experiment(const Scene& scene, const Camera& camera, const RenderSettings& base,
                   const std::string& dir) {
    std::filesystem::create_directories(dir);
    std::ofstream csv(dir + "/results.csv");
    if (!csv) {
        std::fprintf(stderr, "Could not write %s/results.csv\n", dir.c_str());
        return 1;
    }

    RenderSettings s = base;
    s.width = kWidth;
    s.height = kHeight;

    // 1. Reference image and the penumbra mask.
    s.samples = kReferenceSamples;
    s.sampler = Sampler::Stratified;
    s.seed = kReferenceSeed;
    double seconds = 0;
    std::vector<float> vis;
    Image reference = render_image(scene, camera, s, &seconds, &vis);
    save_png(reference, dir + "/reference.png");

    std::vector<std::uint8_t> penumbra(vis.size(), 0);
    Image mask_image(kWidth, kHeight);
    int penumbra_pixels = 0;
    for (std::size_t i = 0; i < vis.size(); ++i) {
        penumbra[i] = vis[i] > kPenumbraLow && vis[i] < kPenumbraHigh;
        penumbra_pixels += penumbra[i];
        mask_image.pixels[i] = penumbra[i] ? Vec3{1, 1, 1} : Vec3{0, 0, 0};
    }
    save_png(mask_image, dir + "/penumbra_mask.png");
    std::printf("reference: %d spp in %.2f s; penumbra = %d pixels (%.1f%% of the image)\n",
                kReferenceSamples, seconds, penumbra_pixels,
                100.0 * penumbra_pixels / double(vis.size()));

    // 2. Test runs: same scene, light, size and threads; only N and the sampler change.
    csv << "sampler,spp,seconds_median,seconds_min,seconds_max,rmse_all,rmse_penumbra\n";
    s.seed = base.seed;
    for (Sampler sampler : {Sampler::Random, Sampler::Stratified}) {
        s.sampler = sampler;
        for (int n : kSampleCounts) {
            s.samples = n;
            std::vector<double> times(kRepeats);
            Image img = render_image(scene, camera, s, &times[0]);
            for (int r = 1; r < kRepeats; ++r) render_image(scene, camera, s, &times[r]);  // same image
            std::sort(times.begin(), times.end());

            double err_all = rmse(img, reference);
            double err_penumbra = rmse(img, reference, &penumbra);
            csv << name_of(sampler) << ',' << n << ',' << times[kRepeats / 2] << ',' << times.front()
                << ',' << times.back() << ',' << err_all << ',' << err_penumbra << '\n';
            save_png(img, dir + "/" + name_of(sampler) + "_" + std::to_string(n) + ".png");
            std::printf("%-10s %4d spp  %7.4f s  RMSE all %.5f  penumbra %.5f\n", name_of(sampler),
                        n, times[kRepeats / 2], err_all, err_penumbra);
        }
    }
    std::printf("Wrote %s/results.csv\n", dir.c_str());
    return 0;
}
