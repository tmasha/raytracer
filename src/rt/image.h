#pragma once

#include "rt/math.h"

#include <filesystem>
#include <vector>

namespace rt {

// Linear-radiance image, row 0 at the top.
class Image {
public:
    Image() = default;
    Image(int width, int height) : w_(width), h_(height), px_(static_cast<std::size_t>(width) * height) {}

    int width() const { return w_; }
    int height() const { return h_; }
    vec3& at(int x, int y) { return px_[static_cast<std::size_t>(y) * w_ + x]; }
    const vec3& at(int x, int y) const { return px_[static_cast<std::size_t>(y) * w_ + x]; }
    const std::vector<vec3>& pixels() const { return px_; }

    // Display-ready 8-bit sRGB: exposure, ACES filmic tone curve, then sRGB encoding.
    std::vector<unsigned char> toDisplay(float exposure = 1.0f) const;

    // Writes .png or .ppm (tone mapped) or .hdr (linear, exposure applied). Throws on failure.
    void save(const std::filesystem::path& path, float exposure = 1.0f) const;

private:
    int w_ = 0, h_ = 0;
    std::vector<vec3> px_;
};

float acesFilm(float x);      // tone curve, maps [0, inf) to [0, 1)
float linearToSrgb(float x);  // x in [0, 1]

}  // namespace rt
