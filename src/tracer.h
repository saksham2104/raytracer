#pragma once

#include "scene.h"

struct TraceResult {
    Vec3 color;
    // Visibility of the light point from the first surface hit: 1 = lit, 0 = in shadow.
    // -1 if the first hit is not a mostly-diffuse surface (sky, light, mirror, glass).
    // Averaged over a pixel's samples this is the fraction of the light that is visible.
    float visibility = -1.0f;
};

// Colour arriving along `ray` (recursive Whitted-style ray tracing).
// (lu, lv) in [0,1)^2 chooses the point on the area light that this sample's
// shadow rays aim at: one shadow ray per sample (paper section 2.3).
TraceResult trace(const Scene& scene, const Ray& ray, float lu, float lv, int max_depth);
