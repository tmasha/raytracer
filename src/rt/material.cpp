#include "rt/material.h"

#include <algorithm>

namespace rt {

float fresnelSchlick(float cosI, float eta) {
    const float sin2T = eta * eta * (1.0f - cosI * cosI);
    if (sin2T >= 1.0f) return 1.0f;  // total internal reflection
    // Use the angle on the optically thinner side so the approximation also holds inside glass.
    const float cosine = eta > 1.0f ? std::sqrt(1.0f - sin2T) : cosI;
    float r0 = (1.0f - eta) / (1.0f + eta);
    r0 *= r0;
    const float x = 1.0f - cosine;
    return r0 + (1.0f - r0) * x * x * x * x * x;
}

vec3 offsetOrigin(const SurfaceHit& hit, const vec3& dir) {
    const float eps = 1e-4f * std::max(1.0f, maxComponent(glm::abs(hit.p)));
    const vec3 n = glm::dot(dir, hit.geometricNormal) >= 0.0f ? hit.geometricNormal : -hit.geometricNormal;
    return hit.p + eps * n;
}

bool scatter(const Material& m, const Ray& in, const SurfaceHit& hit, Rng& rng, Scatter& out) {
    const vec3 d = glm::normalize(in.d);
    vec3 dir;
    switch (m.type) {
        case Material::Type::Light:
            return false;

        case Material::Type::Diffuse:
            // Cosine-weighted sampling cancels the cosine and 1/pi of the Lambertian BRDF.
            dir = sampleCosineHemisphere(hit.normal, rng.next2());
            out.weight = m.color;
            break;

        case Material::Type::Metal:
            dir = glm::reflect(d, hit.normal);
            if (m.roughness > 0.0f) dir = glm::normalize(dir + m.roughness * sampleSphere(rng.next2()));
            out.weight = m.color;
            break;

        case Material::Type::Glass: {
            const float eta = hit.frontFace ? 1.0f / m.ior : m.ior;
            const float cosI = std::min(1.0f, -glm::dot(d, hit.normal));
            if (rng.next() < fresnelSchlick(cosI, eta)) {
                dir = glm::reflect(d, hit.normal);
            } else {
                dir = glm::refract(d, hit.normal, eta);
            }
            out.weight = m.color;
            out.ray = {offsetOrigin(hit, dir), dir};
            return true;  // transmission legitimately crosses the surface
        }
    }
    // Reflected directions must stay above the actual (geometric) surface.
    if (glm::dot(dir, hit.geometricNormal) <= 0.0f) return false;
    out.ray = {offsetOrigin(hit, dir), dir};
    return true;
}

}  // namespace rt
