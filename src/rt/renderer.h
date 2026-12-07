#pragma once

#include "rt/image.h"
#include "rt/scene.h"

#include <functional>

namespace rt {

// Radiance arriving along `ray`, estimated with one path: unidirectional path tracing with
// direct light sampling at diffuse surfaces and Russian roulette after a few bounces.
vec3 tracePath(const Scene& scene, Ray ray, Rng& rng, int maxBounces);

struct RenderProgress {
    int tilesDone;
    int tilesTotal;
};

// Renders the scene with scene.settings (size, samples, bounces, seed). `threads` = 0 uses every core.
// The result is linear radiance; the same seed gives the same image for any thread count.
Image render(const Scene& scene, int threads = 0, const std::function<void(RenderProgress)>& onProgress = nullptr);

}  // namespace rt
