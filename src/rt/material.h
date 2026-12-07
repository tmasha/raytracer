#pragma once

#include "rt/math.h"
#include "rt/primitives.h"

#include <string>

namespace rt {

struct Material {
    enum class Type { Diffuse, Metal, Glass, Light };

    std::string name;
    Type type = Type::Diffuse;
    vec3 color{0.8f};      // albedo (diffuse), reflectance (metal) or tint (glass)
    float roughness = 0.0f;  // metal only: 0 = perfect mirror
    float ior = 1.5f;        // glass only
    vec3 emission{0.0f};     // light only: emitted radiance from the front side

    bool isDelta() const { return type == Type::Glass || type == Type::Metal; }
};

// Result of scattering a ray at a surface: the new ray and the factor its radiance is multiplied by.
struct Scatter {
    Ray ray;
    vec3 weight{1.0f};
};

// Samples how light leaves the surface toward the incoming ray. Returns false if the path ends
// (light sources, or a rough-metal sample that went below the surface).
bool scatter(const Material& m, const Ray& in, const SurfaceHit& hit, Rng& rng, Scatter& out);

// Schlick's approximation of Fresnel reflectance for an interface with relative index `eta`
// (n_incident / n_transmitted) at incidence cosine `cosI`. Returns 1 on total internal reflection.
float fresnelSchlick(float cosI, float eta);

// Ray origin nudged off the surface, to the side that `dir` leaves toward.
vec3 offsetOrigin(const SurfaceHit& hit, const vec3& dir);

}  // namespace rt
