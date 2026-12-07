#include "rt/scene.h"

#include <algorithm>
#include <stdexcept>

namespace rt {

vec3 Sky::radiance(const vec3& dir) const {
    const float y = glm::normalize(dir).y;
    return y >= 0.0f ? glm::mix(horizon, zenith, std::sqrt(y)) : glm::mix(horizon, ground, std::sqrt(-y));
}

MaterialId Scene::addMaterial(const Material& m) {
    materials.push_back(m);
    return static_cast<MaterialId>(materials.size() - 1);
}

MaterialId Scene::findMaterial(const std::string& name) const {
    for (std::size_t i = 0; i < materials.size(); ++i) {
        if (materials[i].name == name) return static_cast<MaterialId>(i);
    }
    throw std::out_of_range("no material named '" + name + "'");
}

void Scene::prepare() {
    // One tree over every primitive: indices [0, S) are spheres, then quads, then triangles.
    std::vector<AABB> boxes;
    boxes.reserve(primitiveCount());
    for (const auto& s : spheres) boxes.push_back(s.bounds());
    for (const auto& q : quads) boxes.push_back(q.bounds());
    for (const auto& t : triangles) boxes.push_back(t.bounds());
    bvh_.build(boxes);

    lights_.clear();
    for (std::uint32_t i = 0; i < spheres.size(); ++i) {
        if (materials.at(spheres[i].material).type == Material::Type::Light) lights_.push_back({true, i});
    }
    for (std::uint32_t i = 0; i < quads.size(); ++i) {
        if (materials.at(quads[i].material).type == Material::Type::Light) lights_.push_back({false, i});
    }
}

bool Scene::intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const {
    const auto nS = static_cast<std::uint32_t>(spheres.size());
    const auto nQ = static_cast<std::uint32_t>(quads.size());
    return bvh_.traverse<false>(r, tMin, tMax, [&](std::uint32_t i, float& tFar) {
        bool h;
        if (i < nS) h = spheres[i].intersect(r, tMin, tFar, hit);
        else if (i < nS + nQ) h = quads[i - nS].intersect(r, tMin, tFar, hit);
        else h = triangles[i - nS - nQ].intersect(r, tMin, tFar, hit);
        if (h) tFar = hit.t;
        return h;
    });
}

bool Scene::occluded(const Ray& r, float tMin, float tMax) const {
    SurfaceHit scratch;
    const auto nS = static_cast<std::uint32_t>(spheres.size());
    const auto nQ = static_cast<std::uint32_t>(quads.size());
    return bvh_.traverse<true>(r, tMin, tMax, [&](std::uint32_t i, float& tFar) {
        if (i < nS) return spheres[i].intersect(r, tMin, tFar, scratch);
        if (i < nS + nQ) return quads[i - nS].intersect(r, tMin, tFar, scratch);
        return triangles[i - nS - nQ].intersect(r, tMin, tFar, scratch);
    });
}

Scene::LightSample Scene::sampleLight(Rng& rng) const {
    const auto pick = std::min(static_cast<std::size_t>(rng.next() * lights_.size()), lights_.size() - 1);
    const LightRef& l = lights_[pick];
    const float choose = 1.0f / static_cast<float>(lights_.size());
    LightSample s;
    if (l.isSphere) {
        const Sphere& sp = spheres[l.index];
        s.normal = sampleSphere(rng.next2());
        s.p = sp.center + sp.radius * s.normal;
        s.emission = materials[sp.material].emission;
        s.pdfArea = choose / sp.area();
    } else {
        const Quad& q = quads[l.index];
        const vec2 u = rng.next2();
        s.p = q.corner + u.x * q.u + u.y * q.v;
        s.normal = q.normal();
        s.emission = materials[q.material].emission;
        s.pdfArea = choose / q.area();
    }
    return s;
}

}  // namespace rt
