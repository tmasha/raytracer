#include "rt/renderer.h"
#include "rt/scene_loader.h"

#include <gtest/gtest.h>

using namespace rt;

namespace {

// Average radiance along one ray over many paths.
vec3 estimate(const Scene& s, const Ray& r, int paths, int maxBounces = 64) {
    Rng rng(42);
    vec3 sum(0.0f);
    for (int i = 0; i < paths; ++i) sum += tracePath(s, r, rng, maxBounces);
    return sum / static_cast<float>(paths);
}

Scene furnace(const Material& m) {
    Scene s;
    s.sky = {vec3(1.0f), vec3(1.0f), vec3(1.0f)};
    s.addMaterial(m);
    s.spheres.push_back({{0, 0, 0}, 1.0f, 0});
    s.prepare();
    return s;
}

}  // namespace

// "Furnace" tests: an object under a uniform white sky. Energy-conserving materials with a white
// colour must look exactly as bright as the sky, so any bias in the integrator shows up here.
TEST(Renderer, WhiteFurnaceDiffuse) {
    Material white;
    white.color = vec3(1.0f);
    const vec3 L = estimate(furnace(white), {{0, 0, 5}, {0, 0, -1}}, 4000);
    EXPECT_NEAR(L.x, 1.0f, 1e-4f);  // convex: every bounce escapes straight to the sky
}

TEST(Renderer, GreyFurnaceDiffuse) {
    Material grey;
    grey.color = vec3(0.5f);
    const vec3 L = estimate(furnace(grey), {{0, 0, 5}, {0, 0, -1}}, 4000);
    EXPECT_NEAR(L.x, 0.5f, 1e-4f);
}

TEST(Renderer, WhiteFurnaceGlass) {
    Material glass;
    glass.type = Material::Type::Glass;
    glass.color = vec3(1.0f);
    const vec3 L = estimate(furnace(glass), {{0.3f, 0.2f, 5}, {0, 0, -1}}, 4000);
    EXPECT_NEAR(L.x, 1.0f, 0.02f);  // only Russian roulette and the bounce limit add noise
}

// Direct lighting from a small area light must match the analytic irradiance.
TEST(Renderer, AreaLightMatchesAnalyticIrradiance) {
    Scene s;
    Material floor;
    floor.color = vec3(0.8f);
    Material lamp;
    lamp.type = Material::Type::Light;
    lamp.emission = vec3(100.0f);
    s.addMaterial(floor);
    s.addMaterial(lamp);
    s.quads.push_back({{-10, 0, -10}, {0, 0, 20}, {20, 0, 0}, 0});              // floor, facing up
    s.quads.push_back({{-0.05f, 2, -0.05f}, {0.1f, 0, 0}, {0, 0, 0.1f}, 1});    // light, facing down
    s.prepare();

    // Small light: E ~= Le * A * cos * cos / d^2 = 100 * 0.01 / 4; L = albedo / pi * E.
    const float expected = 0.8f / kPi * 100.0f * 0.01f / 4.0f;
    const vec3 L = estimate(s, {{0, 1, 0.001f}, {0, -1, 0}}, 4000, 1);
    EXPECT_NEAR(L.x, expected, expected * 0.01f);
}

TEST(Renderer, LightsAreOneSided) {
    Scene s;
    Material lamp;
    lamp.type = Material::Type::Light;
    lamp.emission = vec3(5.0f);
    s.addMaterial(lamp);
    s.quads.push_back({{-1, 0, -1}, {0, 0, 2}, {2, 0, 0}, 0});  // faces up
    s.prepare();
    EXPECT_EQ(estimate(s, {{0, 1, 0}, {0, -1, 0}}, 4).x, 5.0f);
    EXPECT_EQ(estimate(s, {{0, -1, 0}, {0, 1, 0}}, 4).x, 0.0f);
}

TEST(Renderer, ShadowedPointIsDark) {
    Scene s;
    Material floor, lamp, blocker;
    lamp.type = Material::Type::Light;
    lamp.emission = vec3(10.0f);
    s.addMaterial(floor);
    s.addMaterial(lamp);
    s.quads.push_back({{-10, 0, -10}, {0, 0, 20}, {20, 0, 0}, 0});
    s.quads.push_back({{-0.1f, 3, -0.1f}, {0.2f, 0, 0}, {0, 0, 0.2f}, 1});
    s.spheres.push_back({{0, 1.5f, 0}, 0.5f, 0});
    s.prepare();
    const float lit = estimate(s, {{2, 1, 0.001f}, {0, -1, 0}}, 500, 1).x;
    const float shadowed = estimate(s, {{0, 1, 0.001f}, {0, -1, 0}}, 500, 1).x;
    EXPECT_NEAR(lit, 0.8f / kPi * 10.0f * 0.04f * (9.0f / 13.0f) / 13.0f, 3e-4f);  // analytic, as above
    EXPECT_EQ(shadowed, 0.0f);
}

TEST(Renderer, SameImageForAnyThreadCount) {
    Scene s = loadScene(std::filesystem::path(RT_SOURCE_DIR) / "scenes" / "cornell.json");
    s.settings.width = 48;
    s.settings.height = 40;  // not a multiple of the tile size
    s.settings.samples = 4;
    const Image a = render(s, 1);
    const Image b = render(s, 5);
    EXPECT_EQ(a.pixels(), b.pixels());

    s.settings.seed = 2;
    EXPECT_NE(render(s, 3).pixels(), a.pixels());
}

TEST(Renderer, ProgressCoversEveryTile) {
    Scene s = furnace(Material{});
    s.settings.width = 40;
    s.settings.height = 20;
    s.settings.samples = 1;
    int last = 0, total = 0;
    render(s, 3, [&](RenderProgress p) {
        EXPECT_EQ(p.tilesDone, last + 1);
        last = p.tilesDone;
        total = p.tilesTotal;
    });
    EXPECT_EQ(total, 6);  // 3 x 2 tiles of 16 pixels
    EXPECT_EQ(last, total);
}
