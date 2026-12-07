#pragma once

#include "rt/aabb.h"
#include "rt/math.h"

#include <cstdint>

namespace rt {

using MaterialId = std::uint32_t;

struct SurfaceHit {
    float t = kInf;
    vec3 p{0.0f};
    vec3 geometricNormal{0.0f};  // unit, facing the incoming ray
    vec3 normal{0.0f};           // unit shading normal, facing the incoming ray
    bool frontFace = true;       // true if the ray hit the side the surface's normal points to
    MaterialId material = 0;

    void setNormals(const Ray& r, const vec3& outwardGeometric, const vec3& outwardShading) {
        frontFace = glm::dot(r.d, outwardGeometric) < 0.0f;
        geometricNormal = frontFace ? outwardGeometric : -outwardGeometric;
        normal = frontFace ? outwardShading : -outwardShading;
    }
};

struct Sphere {
    vec3 center{0.0f};
    float radius = 1.0f;
    MaterialId material = 0;

    AABB bounds() const { return {center - vec3(radius), center + vec3(radius)}; }
    float area() const { return 4.0f * kPi * radius * radius; }
    bool intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const;
};

// Parallelogram spanned by edges u and v from a corner. Its normal is normalize(cross(u, v)).
struct Quad {
    vec3 corner{0.0f}, u{1.0f, 0.0f, 0.0f}, v{0.0f, 0.0f, 1.0f};
    MaterialId material = 0;

    vec3 normal() const { return glm::normalize(glm::cross(u, v)); }
    float area() const { return glm::length(glm::cross(u, v)); }
    AABB bounds() const;
    bool intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const;
};

struct Triangle {
    vec3 p0{0.0f}, p1{0.0f}, p2{0.0f};
    vec3 n0{0.0f}, n1{0.0f}, n2{0.0f};  // per-vertex normals, used when `smooth` is set
    bool smooth = false;
    MaterialId material = 0;

    vec3 faceNormal() const;
    AABB bounds() const {
        AABB b;
        b.grow(p0);
        b.grow(p1);
        b.grow(p2);
        return b;
    }
    bool intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const;
};

}  // namespace rt
