#pragma once

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <limits>

namespace rt {

using glm::vec2;
using glm::vec3;

inline constexpr float kInf = std::numeric_limits<float>::infinity();
inline constexpr float kPi = 3.14159265358979323846f;

struct Ray {
    vec3 o{0.0f};
    vec3 d{0.0f, 0.0f, -1.0f};
    vec3 at(float t) const { return o + t * d; }
};

inline float maxComponent(const vec3& v) { return std::fmax(v.x, std::fmax(v.y, v.z)); }
inline float luminance(const vec3& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

// PCG32 random number generator (O'Neill, pcg-random.org). Small, fast and seedable per pixel,
// which keeps renders identical no matter how work is split between threads.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 0x853c49e6748fea9bULL, std::uint64_t stream = 0xda3e39cb94b95bdbULL) {
        inc_ = (stream << 1u) | 1u;
        nextU32();
        state_ += seed;
        nextU32();
    }

    std::uint32_t nextU32() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rot = static_cast<std::uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
    }

    // Uniform in [0, 1).
    float next() { return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f); }
    vec2 next2() { return {next(), next()}; }

private:
    std::uint64_t state_ = 0;
    std::uint64_t inc_ = 0;
};

// Orthonormal basis around a unit vector (Duff et al., "Building an Orthonormal Basis, Revisited").
struct Frame {
    vec3 t, b, n;
    explicit Frame(const vec3& normal) : n(normal) {
        const float sign = std::copysign(1.0f, n.z);
        const float a = -1.0f / (sign + n.z);
        const float c = n.x * n.y * a;
        t = vec3(1.0f + sign * n.x * n.x * a, sign * c, -sign * n.x);
        b = vec3(c, sign + n.y * n.y * a, -n.y);
    }
    vec3 toWorld(const vec3& v) const { return v.x * t + v.y * b + v.z * n; }
};

// Concentric mapping of the unit square to the unit disk (Shirley & Chiu).
inline vec2 sampleDisk(vec2 u) {
    u = 2.0f * u - 1.0f;
    if (u.x == 0.0f && u.y == 0.0f) return vec2(0.0f);
    float r, theta;
    if (std::fabs(u.x) > std::fabs(u.y)) {
        r = u.x;
        theta = (kPi / 4.0f) * (u.y / u.x);
    } else {
        r = u.y;
        theta = (kPi / 2.0f) - (kPi / 4.0f) * (u.x / u.y);
    }
    return r * vec2(std::cos(theta), std::sin(theta));
}

// Cosine-weighted direction in the hemisphere around unit normal n (pdf = cos(theta) / pi).
inline vec3 sampleCosineHemisphere(const vec3& n, vec2 u) {
    const vec2 d = sampleDisk(u);
    const float z = std::sqrt(std::fmax(0.0f, 1.0f - d.x * d.x - d.y * d.y));
    return Frame(n).toWorld(vec3(d.x, d.y, z));
}

// Uniform direction on the unit sphere.
inline vec3 sampleSphere(vec2 u) {
    const float z = 1.0f - 2.0f * u.x;
    const float r = std::sqrt(std::fmax(0.0f, 1.0f - z * z));
    const float phi = 2.0f * kPi * u.y;
    return {r * std::cos(phi), r * std::sin(phi), z};
}

}  // namespace rt
