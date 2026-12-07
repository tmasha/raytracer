#include "rt/renderer.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

namespace rt {
namespace {

// Light reaching a diffuse point from one randomly chosen light source (next event estimation).
vec3 directLight(const Scene& scene, const SurfaceHit& hit, const vec3& albedo, Rng& rng) {
    const Scene::LightSample ls = scene.sampleLight(rng);
    const vec3 toLight = ls.p - hit.p;
    const float dist2 = glm::dot(toLight, toLight);
    if (dist2 <= 0.0f) return vec3(0.0f);
    const float dist = std::sqrt(dist2);
    const vec3 wi = toLight / dist;

    const float cosSurface = glm::dot(hit.normal, wi);
    const float cosLight = -glm::dot(ls.normal, wi);  // lights emit from their front side only
    if (cosSurface <= 0.0f || cosLight <= 0.0f || glm::dot(hit.geometricNormal, wi) <= 0.0f) return vec3(0.0f);

    const Ray shadow{offsetOrigin(hit, wi), wi};
    if (scene.occluded(shadow, 0.0f, dist * (1.0f - 1e-3f))) return vec3(0.0f);

    // Lambertian BRDF (albedo / pi) * Le * geometry term / area pdf.
    return albedo * (1.0f / kPi) * ls.emission * (cosSurface * cosLight / (dist2 * ls.pdfArea));
}

}  // namespace

vec3 tracePath(const Scene& scene, Ray ray, Rng& rng, int maxBounces) {
    vec3 radiance(0.0f), throughput(1.0f);
    bool countEmission = true;  // false right after a diffuse bounce, whose light was already sampled directly

    for (int bounce = 0;; ++bounce) {
        SurfaceHit hit;
        if (!scene.intersect(ray, 0.0f, kInf, hit)) {
            radiance += throughput * scene.sky.radiance(ray.d);
            break;
        }
        const Material& m = scene.materials[hit.material];

        if (m.type == Material::Type::Light) {
            if (countEmission && hit.frontFace) radiance += throughput * m.emission;
            break;
        }
        if (bounce >= maxBounces) break;

        if (m.type == Material::Type::Diffuse && scene.hasLights()) {
            radiance += throughput * directLight(scene, hit, m.color, rng);
            countEmission = false;
        } else {
            countEmission = true;
        }

        Scatter s;
        if (!scatter(m, ray, hit, rng, s)) break;
        throughput *= s.weight;
        ray = s.ray;

        // Russian roulette: randomly end dim paths, boosting the survivors to stay unbiased.
        if (bounce >= 3) {
            const float survive = std::clamp(maxComponent(throughput), 0.05f, 0.95f);
            if (rng.next() >= survive) break;
            throughput /= survive;
        }
    }
    return radiance;
}

Image render(const Scene& scene, int threads, const std::function<void(RenderProgress)>& onProgress) {
    const RenderSettings& st = scene.settings;
    Camera camera = scene.camera;
    if (!camera.prepare(st.width, st.height)) throw std::invalid_argument("invalid camera or image size");

    Image image(st.width, st.height);
    constexpr int kTile = 16;
    const int tilesX = (st.width + kTile - 1) / kTile, tilesY = (st.height + kTile - 1) / kTile;
    const int tileCount = tilesX * tilesY;
    const int workers = std::clamp(threads > 0 ? threads : static_cast<int>(std::thread::hardware_concurrency()), 1,
                                   tileCount);

    std::atomic<int> nextTile{0};
    std::mutex progressMutex;
    int done = 0;

    auto work = [&] {
        for (int tile = nextTile++; tile < tileCount; tile = nextTile++) {
            const int x0 = (tile % tilesX) * kTile, y0 = (tile / tilesX) * kTile;
            for (int y = y0; y < std::min(y0 + kTile, st.height); ++y) {
                for (int x = x0; x < std::min(x0 + kTile, st.width); ++x) {
                    // One random stream per pixel: results do not depend on scheduling.
                    Rng rng(static_cast<std::uint64_t>(y) * st.width + x, st.seed);
                    vec3 sum(0.0f);
                    for (int s = 0; s < st.samples; ++s) {
                        const vec2 jitter = st.samples == 1 ? vec2(0.5f) : rng.next2();
                        const Ray r = camera.ray(static_cast<float>(x) + jitter.x, static_cast<float>(y) + jitter.y,
                                                 rng.next2());
                        vec3 L = tracePath(scene, r, rng, st.maxBounces);
                        if (!(L.x == L.x && L.y == L.y && L.z == L.z)) L = vec3(0.0f);  // drop NaNs
                        if (st.clamp > 0.0f) {
                            const float peak = maxComponent(L);
                            if (peak > st.clamp) L *= st.clamp / peak;
                        }
                        sum += L;
                    }
                    image.at(x, y) = sum / static_cast<float>(st.samples);
                }
            }
            if (onProgress) {
                std::lock_guard<std::mutex> lock(progressMutex);
                onProgress({++done, tileCount});
            }
        }
    };

    std::vector<std::thread> pool;
    for (int i = 1; i < workers; ++i) pool.emplace_back(work);
    work();
    for (auto& t : pool) t.join();
    return image;
}

}  // namespace rt
