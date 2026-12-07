#pragma once

#include "rt/math.h"

namespace rt {

// Thin-lens camera. With aperture 0 it is a pinhole; otherwise objects at `focusDistance`
// are sharp and everything else is blurred (depth of field).
class Camera {
public:
    vec3 position{0.0f, 1.0f, 4.0f};
    vec3 target{0.0f, 0.5f, 0.0f};
    vec3 up{0.0f, 1.0f, 0.0f};
    float fovDegrees = 40.0f;   // vertical
    float aperture = 0.0f;      // lens diameter
    float focusDistance = 0.0f; // 0 = distance to target

    // Must be called after changing any field above. Returns false if the setup is degenerate.
    bool prepare(int width, int height);

    // Ray through image position (x, y) in pixels; (0, 0) is the top-left corner of the image.
    // `lens` is a uniform sample in [0,1)^2 for depth of field.
    Ray ray(float x, float y, vec2 lens = vec2(0.5f)) const;

private:
    vec3 origin_{0.0f}, horizontal_{0.0f}, vertical_{0.0f}, topLeft_{0.0f}, right_{0.0f}, upDir_{0.0f};
    float lensRadius_ = 0.0f;
    float invWidth_ = 1.0f, invHeight_ = 1.0f;
};

}  // namespace rt
