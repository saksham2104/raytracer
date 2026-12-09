# CG_03 Distributed Ray Tracing (Team 15)

A C++ CPU ray tracer written from scratch, with a live OpenGL viewer, implementing the soft-shadow
part of *Distributed Ray Tracing* (Cook, Porter, Carpenter, SIGGRAPH 1984). Every pixel sample
also picks one point on a rectangular area light, so averaging the samples gives correct
penumbras. The paper's idea is one value per dimension per sample, not extra shadow rays.

| Part | Implemented |
|---|---|
| Primary | Recursive ray tracer (spheres, plane, Blinn-Phong, mirror, glass) with **soft shadows from a rectangular area light**: one shadow ray per pixel sample to a random point on the light |
| Extension | **Stratified sampling**: N = k² samples; the pixel, the light and the lens are each split into a k×k grid, with one jittered sample per cell and cells shuffled per pixel |
| Stretch goal | **Depth of field** with a thin-lens camera |
| Viewer | **Live OpenGL window**: samples accumulate every frame so the noise fades; an ImGui panel changes the sampler, N, light size and depth of field |
| Experiment | N ∈ {1, 4, 16, 64, 256} × {random, stratified}: RMSE against a 4096-sample reference for the **whole image and the penumbra only**, and the **median of 3** render times |

## Build

Requirements: CMake 3.10+, a C++17 compiler, OpenGL 3.3, GLFW 3 and GLEW.
Dear ImGui and stb_image_write are included in `external/`.

| System | Install the libraries |
|---|---|
| macOS (Homebrew) | `brew install cmake glfw glew` |
| Ubuntu / Debian | `sudo apt install cmake libglfw3-dev libglew-dev` |
| Windows (vcpkg) | `vcpkg install glfw3 glew`, then add `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake` |

```sh
cmake -S . -B build
cmake --build build --config Release
```

The executable is `build/drt` (on Windows: `build\Release\drt.exe`).

## Run

```sh
./build/drt                                              # live viewer
./build/drt --render soft.png --spp 256                  # render to a PNG without a window
./build/drt --render hard.png --light 0 0                # point light: hard shadows
./build/drt --render random16.png --sampler random --spp 16
./build/drt --render dof.png --spp 256 --aperture 0.15 --focus 7
./build/drt --help                                       # all options
```

**Viewer panel:**
- Random / Stratified sampler and the number of samples N.
- Light width and depth (0 × 0 = point light).
- Depth of field with aperture and focus distance.
- Maximum bounces.
- "Show light visibility": grey marks the penumbra.
- Restart and Save PNG buttons.

Any change restarts the accumulation, so the noise can be watched fading again. Esc closes the window.

## Experiment

```sh
./build/drt --experiment results                      # about 6 s on 10 cores
python3 scripts/plot_results.py results/results.csv   # needs matplotlib and numpy
```

This writes:
- `results/results.csv`: sampler, spp, seconds (median/min/max), rmse_all, rmse_penumbra;
- every rendered image, `reference.png` and `penumbra_mask.png`;
- the plots `error_vs_spp.png` and `time_vs_spp.png`.

The script also prints the fitted convergence slopes. The settings are constants at the top of
`src/experiment.cpp`.

Results on the development machine (Apple M5, 10 threads, 320×240):

| | random | stratified |
|---|---|---|
| RMSE at 256 spp, whole image | 0.0041 | 0.0021 |
| RMSE at 256 spp, penumbra | 0.0106 | 0.0054 |
| slope of log RMSE vs log N | −0.50 | −0.61 |
| time at 256 spp | 0.21 s | 0.23 s |

Random sampling follows the Monte Carlo 1/√N rate. Stratified sampling converges faster and halves
the error at 256 spp, for a small extra cost. Most of the error is in the penumbra.

## Code structure

```
src/vec3.h            Vec3 and Ray
src/rng.h             stateless hash random numbers; random and stratified 2D samples
src/scene.h/.cpp      materials, spheres, plane, rectangular light, the scene, intersection tests
src/camera.h          look-at camera with a thin lens (depth of field)
src/tracer.h/.cpp     shading: shadow ray to the area light, Blinn-Phong, mirror, glass (Snell + Fresnel)
src/renderer.h/.cpp   progressive accumulation of samples, multithreaded with std::thread
src/image.h/.cpp      gamma, PNG output, RMSE with an optional mask
src/viewer.h/.cpp     GLFW window, OpenGL texture + full-screen triangle shader, ImGui panel
src/experiment.h/.cpp the experiment
src/main.cpp          command-line interface
scripts/plot_results.py  plots for the experiment
external/             Dear ImGui 1.78, stb_image_write (third party)
```

## Notes

- The ray tracer is written from scratch. The idea of a small, readable ray tracer was inspired by
  tinyraytracer (ssloy); no code was copied from it.
- Random numbers come from a hash of (pixel, sample, dimension, seed). Any sample can be computed
  in any order, so the image is identical for any number of threads.
- Simplifications: light points are sampled uniformly over the light's area; light intensity has
  no distance falloff; highlights use Blinn-Phong instead of glossy rays; shadow rays treat glass
  as opaque.

## Credits

- R. L. Cook, T. Porter, L. Carpenter, *Distributed Ray Tracing*, SIGGRAPH 1984. DOI 10.1145/800031.808590.
- Dear ImGui 1.78 by Omar Cornut (MIT licence, `external/imgui/LICENSE.txt`).
- `stb_image_write.h` by Sean Barrett (public domain).
- The `lowbias32` integer hash by Chris Wellons (public domain).
