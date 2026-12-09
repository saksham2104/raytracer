#include "scene.h"

#include <algorithm>
#include <cmath>

Vec3 Material::albedo_at(const Vec3& p) const {
    if (!checker) return color;
    // floor() (not int()) so the squares are also 1x1 for negative coordinates.
    int parity = (int(std::floor(p.x)) + int(std::floor(p.z))) & 1;
    return parity ? color2 : color;
}

Vec3 Scene::sky(const Vec3& dir) const {
    float t = 0.5f * (dir.y + 1.0f);  // 0 looking straight down, 1 straight up
    Vec3 horizon = {0.85f, 0.88f, 0.95f}, zenith = {0.35f, 0.5f, 0.8f};
    return horizon * (1 - t) + zenith * t;
}

namespace {

// Ray-sphere intersection by the quadratic formula.
// |o + t d - c|^2 = r^2 with |d| = 1 gives t^2 + 2 t (oc.d) + (oc.oc - r^2) = 0.
// Writes the smallest root in (kTMin, t_max).
bool hit_sphere(const Sphere& s, const Ray& ray, float t_max, float& t) {
    Vec3 oc = ray.origin - s.center;
    float half_b = dot(oc, ray.dir);
    float c = dot(oc, oc) - s.radius * s.radius;
    float disc = half_b * half_b - c;   // quarter of the discriminant
    if (disc < 0) return false;         // the ray misses the sphere
    float root = std::sqrt(disc);
    float t_near = -half_b - root, t_far = -half_b + root;
    if (t_near > kTMin && t_near < t_max) { t = t_near; return true; }
    if (t_far > kTMin && t_far < t_max) { t = t_far; return true; }  // origin inside the sphere
    return false;
}

// Ray-plane: (o + t d - p).n = 0  =>  t = (p - o).n / (d.n)
bool hit_plane(const Plane& pl, const Ray& ray, float t_max, float& t) {
    float denom = dot(ray.dir, pl.normal);
    if (std::abs(denom) < 1e-6f) return false;  // ray parallel to the plane
    float tt = dot(pl.point - ray.origin, pl.normal) / denom;
    if (tt <= kTMin || tt >= t_max) return false;
    t = tt;
    return true;
}

// The light rectangle only emits downwards, so only rays going up can see it.
bool hit_light(const RectLight& l, const Ray& ray, float t_max, float& t) {
    if (ray.dir.y <= 0 || l.width <= 0 || l.depth <= 0) return false;
    float tt = (l.center.y - ray.origin.y) / ray.dir.y;
    if (tt <= kTMin || tt >= t_max) return false;
    Vec3 p = ray.at(tt);
    if (std::abs(p.x - l.center.x) > l.width / 2 || std::abs(p.z - l.center.z) > l.depth / 2) return false;
    t = tt;
    return true;
}

}  // namespace

bool intersect(const Scene& scene, const Ray& ray, float t_max, Hit& hit) {
    t_max = std::min(t_max, kTMax);
    bool found = false;
    float t;
    for (const Sphere& s : scene.spheres) {
        if (!hit_sphere(s, ray, t_max, t)) continue;
        t_max = t;  // later objects must be closer than this one
        found = true;
        hit.t = t;
        hit.point = ray.at(t);
        // normalize() rather than dividing by the radius: rounding can put the
        // hit point slightly off the surface, and a normal that is not exactly
        // unit length makes repeated mirror/glass bounces drift (and end in NaN).
        hit.normal = normalize(hit.point - s.center);
        hit.material = s.material;
    }
    for (const Plane& pl : scene.planes) {
        if (!hit_plane(pl, ray, t_max, t)) continue;
        t_max = t;
        found = true;
        hit.t = t;
        hit.point = ray.at(t);
        hit.normal = pl.normal;
        hit.material = pl.material;
    }
    if (hit_light(scene.light, ray, t_max, t)) {
        found = true;
        hit.t = t;
        hit.point = ray.at(t);
        hit.normal = {0, -1, 0};
        hit.material = kLightMaterial;
    }
    return found;
}

bool occluded(const Scene& scene, const Ray& ray, float t_max) {
    float t;
    for (const Sphere& s : scene.spheres)
        if (hit_sphere(s, ray, t_max, t)) return true;
    for (const Plane& pl : scene.planes)
        if (hit_plane(pl, ray, t_max, t)) return true;
    return false;
}

Scene build_scene() {
    Scene scene;

    Material floor;
    floor.checker = true;
    floor.color = {0.82f, 0.80f, 0.74f};   // cream
    floor.color2 = {0.30f, 0.33f, 0.38f};  // slate

    Material matte_red;
    matte_red.color = {0.80f, 0.20f, 0.15f};
    matte_red.specular = 0.3f;
    matte_red.shininess = 40;

    Material matte_blue;
    matte_blue.color = {0.20f, 0.35f, 0.80f};
    matte_blue.specular = 0.3f;
    matte_blue.shininess = 40;

    Material mirror;
    mirror.color = {0.9f, 0.9f, 0.9f};
    mirror.diffuse = 0.05f;
    mirror.mirror = 0.9f;

    Material glass;
    glass.diffuse = 0.0f;
    glass.specular = 0.6f;
    glass.shininess = 200;
    glass.glass = 1.0f;
    glass.ior = 1.5f;

    scene.materials = {floor, matte_red, matte_blue, mirror, glass};
    enum { kFloor, kRed, kBlue, kMirror, kGlass };

    scene.planes = {{{0, 0, 0}, {0, 1, 0}, kFloor}};
    scene.spheres = {
        {{-1.8f, 0.8f, 0.2f}, 0.8f, kRed},     // resting on the floor: sharp contact shadow
        {{0.0f, 1.7f, -0.4f}, 0.6f, kBlue},    // floating 1.1 above the floor: wide penumbra
        {{2.6f, 1.0f, -1.5f}, 1.0f, kMirror},  // reflects the scene and the light
        {{1.1f, 0.5f, 2.6f}, 0.5f, kGlass},    // in front, for depth of field and refraction
    };
    scene.light.center = {0.0f, 5.5f, 0.5f};
    return scene;
}
