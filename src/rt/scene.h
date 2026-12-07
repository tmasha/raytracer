#pragma once

#include "rt/bvh.h"
#include "rt/camera.h"
#include "rt/material.h"
#include "rt/primitives.h"

#include <string>
#include <vector>

namespace rt {

// Light arriving from directions where nothing is hit: a vertical gradient.
struct Sky {
    vec3 zenith{0.0f};   // straight up
    vec3 horizon{0.0f};
    vec3 ground{0.0f};   // straight down

    vec3 radiance(const vec3& dir) const;
};

struct RenderSettings {
    int width = 960;
    int height = 540;
    int samples = 64;     // paths per pixel
    int maxBounces = 12;
    float exposure = 1.0f;
    float clamp = 10.0f;  // limit on a single path's brightness, removes rare "firefly" pixels (0 = off)
    std::uint32_t seed = 1;
};

class Scene {
public:
    Camera camera;
    Sky sky;
    RenderSettings settings;
    std::vector<Material> materials;
    std::vector<Sphere> spheres;
    std::vector<Quad> quads;
    std::vector<Triangle> triangles;

    MaterialId addMaterial(const Material& m);
    MaterialId findMaterial(const std::string& name) const;  // throws std::out_of_range

    // Builds the acceleration structure and the list of lights. Call after adding or changing
    // geometry and before rendering.
    void prepare();

    bool intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const;
    bool occluded(const Ray& r, float tMin, float tMax) const;

    // A point sampled on a light, for direct lighting.
    struct LightSample {
        vec3 p, normal, emission;
        float pdfArea;  // probability density per unit area, including the choice of light
    };
    bool hasLights() const { return !lights_.empty(); }
    LightSample sampleLight(Rng& rng) const;

    std::size_t primitiveCount() const { return spheres.size() + quads.size() + triangles.size(); }
    const Bvh& bvh() const { return bvh_; }

private:
    struct LightRef {
        bool isSphere;
        std::uint32_t index;
    };
    std::vector<LightRef> lights_;
    Bvh bvh_;
};

}  // namespace rt
