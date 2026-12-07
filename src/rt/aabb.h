#pragma once

#include "rt/math.h"

#include <utility>

namespace rt {

struct AABB {
    vec3 lo{kInf};
    vec3 hi{-kInf};

    bool valid() const { return lo.x <= hi.x && lo.y <= hi.y && lo.z <= hi.z; }
    vec3 center() const { return 0.5f * (lo + hi); }
    vec3 size() const { return hi - lo; }
    float surfaceArea() const {
        if (!valid()) return 0.0f;
        const vec3 s = size();
        return 2.0f * (s.x * s.y + s.y * s.z + s.z * s.x);
    }
    void grow(const vec3& p) {
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    void grow(const AABB& b) {
        lo = glm::min(lo, b.lo);
        hi = glm::max(hi, b.hi);
    }

    // Slab test against [tMin, tMax]; invD = 1 / ray direction. NaNs (0 * inf) are ignored by
    // the comparison order, so rays lying exactly in a slab plane are handled.
    bool hit(const Ray& r, const vec3& invD, float tMin, float tMax) const {
        for (int a = 0; a < 3; ++a) {
            float t0 = (lo[a] - r.o[a]) * invD[a];
            float t1 = (hi[a] - r.o[a]) * invD[a];
            if (invD[a] < 0.0f) std::swap(t0, t1);
            if (t0 > tMin) tMin = t0;
            if (t1 < tMax) tMax = t1;
            if (tMax < tMin) return false;
        }
        return true;
    }
};

}  // namespace rt
