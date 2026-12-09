#pragma once

#include <vector>

#include "vec3.h"

struct Material {
    Vec3 color = {0.8f, 0.8f, 0.8f};  // diffuse colour (albedo)
    float diffuse = 1.0f;             // weight of the Lambert term
    float specular = 0.0f;            // weight of the Blinn-Phong highlight
    float shininess = 32.0f;          // highlight exponent: higher = smaller, sharper highlight
    float mirror = 0.0f;              // fraction of light reflected (perfect mirror)
    float glass = 0.0f;               // fraction of light passed into glass (reflection + refraction)
    float ior = 1.5f;                 // index of refraction of the glass
    bool checker = false;             // floor only: alternate `color` and `color2` in 1x1 squares
    Vec3 color2;

    Vec3 albedo_at(const Vec3& p) const;
};

struct Sphere {
    Vec3 center;
    float radius;
    int material;  // index into Scene::materials
};

// Infinite plane through `point` with unit `normal`.
struct Plane {
    Vec3 point;
    Vec3 normal;
    int material;
};

// Horizontal rectangle light facing down (paper section 2.3: an area light).
// width = 0 and depth = 0 make it a point light, which gives hard shadows.
struct RectLight {
    Vec3 center;
    float width = 2.0f;   // size along x
    float depth = 1.0f;   // size along z
    Vec3 emission = {1.0f, 0.95f, 0.85f};

    // Point (u, v) in [0,1)^2 on the rectangle; (0.5, 0.5) is the centre.
    Vec3 point(float u, float v) const {
        return center + Vec3{(u - 0.5f) * width, 0.0f, (v - 0.5f) * depth};
    }
};

struct Scene {
    std::vector<Material> materials;
    std::vector<Sphere> spheres;
    std::vector<Plane> planes;
    RectLight light;
    Vec3 ambient = {0.08f, 0.09f, 0.11f};  // constant fill light, so shadows are not pure black

    // Sky seen by rays that hit nothing: vertical gradient.
    Vec3 sky(const Vec3& dir) const;
};

constexpr int kLightMaterial = -1;  // Hit::material value when a ray hits the light itself

struct Hit {
    float t = 0;
    Vec3 point;
    Vec3 normal;   // unit, points out of the surface (towards the outside of a sphere)
    int material = 0;
};

// Hits closer than this are ignored, so a ray leaving a surface does not hit
// that same surface again because of rounding ("shadow acne").
constexpr float kTMin = 1e-3f;

// Hits farther than this count as sky. The floor is infinite, and points
// millions of units away lose so much float precision that their shadow rays
// would hit the floor itself (a bright/dark line at the horizon).
constexpr float kTMax = 1000.0f;

// Nearest hit along the ray with t in (kTMin, min(t_max, kTMax)), including the light rectangle.
bool intersect(const Scene& scene, const Ray& ray, float t_max, Hit& hit);

// True if any sphere or plane blocks the ray before t_max (shadow rays).
// Stops at the first blocker, so it is cheaper than intersect().
bool occluded(const Scene& scene, const Ray& ray, float t_max);

// Our demo scene: checker floor, a sphere resting on the floor, a floating
// sphere, a mirror sphere, a glass sphere and one rectangular light overhead.
Scene build_scene();
