#include "rt/camera.h"

namespace rt {

bool Camera::prepare(int width, int height) {
    const vec3 toTarget = target - position;
    if (width <= 0 || height <= 0 || glm::length(toTarget) == 0.0f) return false;
    const vec3 forward = glm::normalize(toTarget);
    const vec3 side = glm::cross(forward, up);
    if (glm::length(side) < 1e-6f || !(fovDegrees > 0.0f && fovDegrees < 180.0f)) return false;

    right_ = glm::normalize(side);
    upDir_ = glm::cross(right_, forward);
    const float focus = focusDistance > 0.0f ? focusDistance : glm::length(toTarget);
    const float halfH = std::tan(glm::radians(fovDegrees) * 0.5f) * focus;
    const float halfW = halfH * static_cast<float>(width) / static_cast<float>(height);

    origin_ = position;
    horizontal_ = 2.0f * halfW * right_;
    vertical_ = -2.0f * halfH * upDir_;
    topLeft_ = position + focus * forward - halfW * right_ + halfH * upDir_;
    lensRadius_ = 0.5f * aperture;
    invWidth_ = 1.0f / static_cast<float>(width);
    invHeight_ = 1.0f / static_cast<float>(height);
    return true;
}

Ray Camera::ray(float x, float y, vec2 lens) const {
    const vec3 onFocusPlane = topLeft_ + (x * invWidth_) * horizontal_ + (y * invHeight_) * vertical_;
    vec3 from = origin_;
    if (lensRadius_ > 0.0f) {
        const vec2 l = lensRadius_ * sampleDisk(lens);
        from += l.x * right_ + l.y * upDir_;
    }
    return {from, glm::normalize(onFocusPlane - from)};
}

}  // namespace rt
