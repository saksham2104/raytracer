#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "camera.h"
#include "experiment.h"
#include "renderer.h"
#include "scene.h"
#include "viewer.h"

namespace {

void print_usage() {
    std::printf(
        "Usage:\n"
        "  drt [options]                    open the live OpenGL viewer\n"
        "  drt --render FILE.png [options]  render without a window and save a PNG\n"
        "  drt --experiment DIR [options]   run the experiment, write CSV and images to DIR\n"
        "Options (defaults in brackets):\n"
        "  --width N, --height N  image size                          [640 x 480]\n"
        "  --spp N                samples per pixel                   [64]\n"
        "  --sampler NAME         random | stratified                 [stratified]\n"
        "  --light W D            area light width and depth          [2 1]\n"
        "                         (0 0 = point light, hard shadows)\n"
        "  --aperture R           lens radius, 0 = pinhole            [0]\n"
        "  --focus D              focus distance                      [7]\n"
        "  --depth N              max mirror/glass bounces            [5]\n"
        "  --seed N               random seed                         [1]\n"
        "  --threads N            worker threads, 0 = all cores       [0]\n"
        "Stratified sampling needs N = 1, 4, 16, 64, 256, 1024, ...\n");
}

}  // namespace

int main(int argc, char** argv) {
    Scene scene = build_scene();
    Camera camera;
    RenderSettings settings;
    std::string render_path, experiment_dir;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Missing value for %s\n", arg.c_str());
                std::exit(1);
            }
            return argv[++i];
        };
        auto number = [&]() { return std::atof(next().c_str()); };

        if (arg == "-h" || arg == "--help") { print_usage(); return 0; }
        else if (arg == "--render")     render_path = next();
        else if (arg == "--experiment") experiment_dir = next();
        else if (arg == "--width")      settings.width = int(number());
        else if (arg == "--height")     settings.height = int(number());
        else if (arg == "--spp")        settings.samples = int(number());
        else if (arg == "--aperture")   camera.aperture = float(number());
        else if (arg == "--focus")      camera.focus_distance = float(number());
        else if (arg == "--depth")      settings.max_depth = int(number());
        else if (arg == "--seed")       settings.seed = std::uint32_t(std::strtoul(next().c_str(), nullptr, 10));
        else if (arg == "--threads")    settings.threads = int(number());
        else if (arg == "--light") {
            scene.light.width = float(number());
            scene.light.depth = float(number());
        } else if (arg == "--sampler") {
            std::string name = next();
            if (name == "random") settings.sampler = Sampler::Random;
            else if (name == "stratified") settings.sampler = Sampler::Stratified;
            else {
                std::fprintf(stderr, "Unknown sampler: %s\n", name.c_str());
                return 1;
            }
        } else {
            std::fprintf(stderr, "Unknown option: %s\n\n", arg.c_str());
            print_usage();
            return 1;
        }
    }

    if (settings.width < 1 || settings.height < 1 || settings.samples < 1) {
        std::fprintf(stderr, "width, height and spp must be at least 1\n");
        return 1;
    }
    if (settings.sampler == Sampler::Stratified && !is_power_of_four(settings.samples)) {
        std::fprintf(stderr, "Stratified sampling needs spp = 1, 4, 16, 64, 256, 1024, ...\n");
        return 1;
    }
    if (scene.light.width < 0 || scene.light.depth < 0 || camera.aperture < 0) {
        std::fprintf(stderr, "Light size and aperture must not be negative\n");
        return 1;
    }

    if (!experiment_dir.empty()) return run_experiment(scene, camera, settings, experiment_dir);

    if (!render_path.empty()) {
        double seconds = 0;
        Image img = render_image(scene, camera, settings, &seconds);
        if (!save_png(img, render_path)) {
            std::fprintf(stderr, "Could not write %s\n", render_path.c_str());
            return 1;
        }
        std::printf("%dx%d, %d spp, %s, %.3f s -> %s\n", settings.width, settings.height,
                    settings.samples, settings.sampler == Sampler::Random ? "random" : "stratified",
                    seconds, render_path.c_str());
        return 0;
    }

    return run_viewer(scene, camera, settings);
}
