#include "rt/primitives.h"

namespace rt {

bool Sphere::intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const {
    const vec3 oc = r.o - center;
    const float a = glm::dot(r.d, r.d);
    const float halfB = glm::dot(oc, r.d);
    // Computing c via the projection onto the ray is more accurate for distant spheres.
    const vec3 perp = oc - (halfB / a) * r.d;
    const float disc = a * (radius * radius - glm::dot(perp, perp));
    if (disc < 0.0f) return false;

    const float root = std::sqrt(disc);
    const float q = halfB > 0.0f ? -(halfB + root) : -(halfB - root);
    if (q == 0.0f) return false;  // grazing ray starting at the tangent point
    float t0 = q / a;
    float t1 = (glm::dot(oc, oc) - radius * radius) / q;
    if (t0 > t1) std::swap(t0, t1);
    float t = t0;
    if (t <= tMin || t >= tMax) {
        t = t1;
        if (t <= tMin || t >= tMax) return false;
    }

    hit.t = t;
    hit.p = r.at(t);
    const vec3 n = (hit.p - center) / radius;
    hit.setNormals(r, n, n);
    hit.material = material;
    return true;
}

AABB Quad::bounds() const {
    AABB b;
    b.grow(corner);
    b.grow(corner + u);
    b.grow(corner + v);
    b.grow(corner + u + v);
    // Pad flat boxes so axis-aligned quads still have volume.
    b.lo -= vec3(1e-4f);
    b.hi += vec3(1e-4f);
    return b;
}

bool Quad::intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const {
    const vec3 n = glm::cross(u, v);
    const float denom = glm::dot(n, r.d);
    if (std::fabs(denom) < 1e-12f) return false;

    const float t = glm::dot(n, corner - r.o) / denom;
    if (t <= tMin || t >= tMax) return false;

    // Express the hit point in the (u, v) coordinates of the parallelogram.
    const vec3 p = r.at(t);
    const vec3 w = n / glm::dot(n, n);
    const vec3 rel = p - corner;
    const float a = glm::dot(w, glm::cross(rel, v));
    const float b = glm::dot(w, glm::cross(u, rel));
    if (a < 0.0f || a > 1.0f || b < 0.0f || b > 1.0f) return false;

    hit.t = t;
    hit.p = p;
    const vec3 nn = glm::normalize(n);
    hit.setNormals(r, nn, nn);
    hit.material = material;
    return true;
}

vec3 Triangle::faceNormal() const {
    const vec3 n = glm::cross(p1 - p0, p2 - p0);
    const float len = glm::length(n);
    return len > 0.0f ? n / len : vec3(0.0f, 1.0f, 0.0f);
}

bool Triangle::intersect(const Ray& r, float tMin, float tMax, SurfaceHit& hit) const {
    // Möller–Trumbore.
    const vec3 e1 = p1 - p0;
    const vec3 e2 = p2 - p0;
    const vec3 pv = glm::cross(r.d, e2);
    const float det = glm::dot(e1, pv);
    if (std::fabs(det) < 1e-14f) return false;
    const float inv = 1.0f / det;
    const vec3 s = r.o - p0;
    const float b1 = glm::dot(s, pv) * inv;
    if (b1 < 0.0f || b1 > 1.0f) return false;
    const vec3 qv = glm::cross(s, e1);
    const float b2 = glm::dot(r.d, qv) * inv;
    if (b2 < 0.0f || b1 + b2 > 1.0f) return false;
    const float t = glm::dot(e2, qv) * inv;
    if (t <= tMin || t >= tMax) return false;

    hit.t = t;
    hit.p = r.at(t);
    const vec3 g = faceNormal();
    vec3 shading = g;
    if (smooth) {
        const vec3 s2 = (1.0f - b1 - b2) * n0 + b1 * n1 + b2 * n2;
        const float len = glm::length(s2);
        if (len > 0.0f) shading = s2 / len;
        // Keep the shading normal on the same side as the geometric one.
        if (glm::dot(shading, g) < 0.0f) shading = -shading;
    }
    hit.setNormals(r, g, shading);
    hit.material = material;
    return true;
}

}  // namespace rt
