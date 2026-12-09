#pragma once

#include <string>

#include "camera.h"
#include "renderer.h"
#include "scene.h"

// The proposal's experiment: how fast does noise fall with more samples, and
// how much better is stratified than random sampling?
// For N in {1, 4, 16, 64, 256} and both samplers it measures the error (RMSE)
// against a 4096-sample reference, for the whole image and for the penumbra
// only, and the median of 3 render times. Image size and lists are constants
// in experiment.cpp. Writes DIR/results.csv and PNG images. Returns 0 on success.
int run_experiment(const Scene& scene, const Camera& camera, const RenderSettings& base,
                   const std::string& dir);
