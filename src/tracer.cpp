#include "tracer.h"

#include <algorithm>
#include <cmath>

namespace {

// Mirror direction of d about the normal n. Normalized so rounding errors
// cannot build up over many bounces (ray-sphere tests assume |dir| = 1).
Vec3 reflect(const Vec3& d, const Vec3& n) { return normalize(d - n * (2.0f * dot(d, n))); }

// Snell's law, n1 sin(i) = n2 sin(t), in vector form. eta = n1 / n2, and n
// points against d. Returns false on total internal reflection.
bool refract(const Vec3& d, const Vec3& n, float eta, Vec3& out) {
    float cos_i = -dot(d, n);
    float sin2_t = eta * eta * (1.0f - cos_i * cos_i);
    if (sin2_t > 1.0f) return false;
    float cos_t = std::sqrt(1.0f - sin2_t);
    out = normalize(d * eta + n * (eta * cos_i - cos_t));
    return true;
}

// Schlick's approximation of the Fresnel factor: the fraction of light that
// glass reflects. Small when looking straight on, 1 at grazing angles.
float schlick(float cos_i, float ior) {
    float r0 = (1.0f - ior) / (1.0f + ior);
    r0 *= r0;
    return r0 + (1.0f - r0) * std::pow(1.0f - cos_i, 5.0f);
}

Vec3 radiance(const Scene& scene, const Ray& ray, float lu, float lv, int depth, int max_depth,
              float* visibility) {
    if (depth > max_depth) return {0, 0, 0};  // stop the recursion: no more light along this path

    Hit hit;
    if (!intersect(scene, ray, 1e30f, hit)) return scene.sky(ray.dir);
    if (hit.material == kLightMaterial) return scene.light.emission;

    const Material& m = scene.materials[hit.material];
    bool outside = dot(ray.dir, hit.normal) < 0;
    Vec3 n = outside ? hit.normal : -hit.normal;  // normal on the side the ray came from
    Vec3 albedo = m.albedo_at(hit.point);

    Vec3 color = scene.ambient * albedo * m.diffuse;

    // Direct light: ONE shadow ray to this sample's point on the area light.
    // Averaged over many samples, the fraction of rays that reach the light is
    // the fraction of the light that is visible, which gives the penumbra.
    Vec3 to_light = scene.light.point(lu, lv) - hit.point;
    float dist = length(to_light);
    Vec3 L = to_light / dist;
    float lit = 0.0f;
    if (dot(n, L) > 0 && !occluded(scene, {hit.point, L}, dist - kTMin)) lit = 1.0f;
    if (visibility && m.diffuse > 0.5f) *visibility = lit;

    if (lit > 0) {
        float lambert = dot(n, L);
        Vec3 H = normalize(L - ray.dir);  // half vector between light and viewer (Blinn-Phong)
        float highlight = std::pow(std::max(0.0f, dot(n, H)), m.shininess);
        color += (albedo * (m.diffuse * lambert) + Vec3{1, 1, 1} * (m.specular * highlight)) * scene.light.emission;
    }

    // Perfect mirror reflection.
    if (m.mirror > 0) {
        Ray r = {hit.point, reflect(ray.dir, n)};
        color += radiance(scene, r, lu, lv, depth + 1, max_depth, nullptr) * m.mirror;
    }

    // Glass: split between reflection and refraction by the Fresnel factor.
    if (m.glass > 0) {
        float eta = outside ? 1.0f / m.ior : m.ior;  // n1 / n2
        float cos_i = -dot(ray.dir, n);
        Vec3 refr;
        bool can_refract = refract(ray.dir, n, eta, refr);
        float fresnel = can_refract ? schlick(cos_i, m.ior) : 1.0f;  // 1 = total internal reflection
        Ray r = {hit.point, reflect(ray.dir, n)};
        color += radiance(scene, r, lu, lv, depth + 1, max_depth, nullptr) * (m.glass * fresnel);
        if (can_refract) {
            Ray t = {hit.point, refr};
            color += radiance(scene, t, lu, lv, depth + 1, max_depth, nullptr) * (m.glass * (1.0f - fresnel));
        }
    }
    return color;
}

}  // namespace

TraceResult trace(const Scene& scene, const Ray& ray, float lu, float lv, int max_depth) {
    TraceResult result;
    result.color = radiance(scene, ray, lu, lv, 0, max_depth, &result.visibility);
    return result;
}
