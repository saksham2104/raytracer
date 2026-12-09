#pragma once

#include <cmath>

#include "vec3.h"

// Look-at camera with a thin lens.
// aperture = 0 is a pinhole camera: every ray starts at `position`, all sharp.
struct Camera {
    Vec3 position = {0.0f, 2.2f, 7.0f};
    Vec3 target = {0.0f, 0.8f, 0.0f};
    float vfov_deg = 40.0f;         // vertical field of view
    float aperture = 0.0f;          // lens radius (0 = pinhole)
    float focus_distance = 7.0f;    // distance along the view axis that is in perfect focus

    // Ray through image position (px, py), in pixels from the top-left corner,
    // leaving the lens at point (lu, lv) in [0,1)^2.
    Ray make_ray(float px, float py, int width, int height, float lu, float lv) const {
        // Camera frame: w points backwards, u right, v up.
        Vec3 w = normalize(position - target);
        Vec3 u = normalize(cross({0, 1, 0}, w));
        Vec3 v = cross(w, u);

        // Image position -> offsets on a plane 1 unit in front of the camera.
        float half_h = std::tan(vfov_deg * kPi / 360.0f);
        float half_w = half_h * float(width) / float(height);
        float sx = (2.0f * px / float(width) - 1.0f) * half_w;
        float sy = (1.0f - 2.0f * py / float(height)) * half_h;

        // Depth of field (paper section 3): the pinhole ray meets the focal
        // plane at focus_point. Rays from every lens point aim at that point,
        // so the focal plane stays sharp and everything else blurs.
        Vec3 focus_point = position + (u * sx + v * sy - w) * focus_distance;

        // Uniform point on the lens disk: r = sqrt(lu) because area grows with r^2.
        float r = aperture * std::sqrt(lu), phi = 2.0f * kPi * lv;
        Vec3 lens_point = position + u * (r * std::cos(phi)) + v * (r * std::sin(phi));

        return {lens_point, normalize(focus_point - lens_point)};
    }
};
