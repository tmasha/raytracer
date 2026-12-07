#include "rt/material.h"

#include <gtest/gtest.h>

using namespace rt;

namespace {
SurfaceHit floorHit() {
    SurfaceHit h;
    h.p = {0, 0, 0};
    h.normal = h.geometricNormal = {0, 1, 0};
    h.frontFace = true;
    return h;
}
const Ray kDown{{-1, 1, 0}, glm::normalize(vec3(1, -1, 0))};
}  // namespace

TEST(Material, DiffuseScattersIntoUpperHemisphereWithCosineDistribution) {
    Material m;
    m.color = vec3(0.5f);
    Rng rng(1);
    double sumCos = 0;
    const int n = 20000;
    for (int i = 0; i < n; ++i) {
        Scatter s;
        ASSERT_TRUE(scatter(m, kDown, floorHit(), rng, s));
        ASSERT_GT(s.ray.d.y, 0.0f);
        EXPECT_EQ(s.weight, vec3(0.5f));
        sumCos += s.ray.d.y;
    }
    EXPECT_NEAR(sumCos / n, 2.0 / 3.0, 0.01);  // E[cos] for a cosine-weighted hemisphere
}

TEST(Material, MirrorReflects) {
    Material m;
    m.type = Material::Type::Metal;
    Rng rng(1);
    Scatter s;
    ASSERT_TRUE(scatter(m, kDown, floorHit(), rng, s));
    EXPECT_NEAR(s.ray.d.x, kDown.d.x, 1e-6f);
    EXPECT_NEAR(s.ray.d.y, -kDown.d.y, 1e-6f);
    EXPECT_GT(s.ray.o.y, 0.0f);  // origin nudged off the surface
}

TEST(Material, FresnelSchlick) {
    EXPECT_NEAR(fresnelSchlick(1.0f, 1.0f / 1.5f), 0.04f, 1e-4f);  // head-on glass: 4%
    EXPECT_NEAR(fresnelSchlick(0.0f, 1.0f / 1.5f), 1.0f, 1e-4f);   // grazing: all reflected
    EXPECT_EQ(fresnelSchlick(0.3f, 1.5f), 1.0f);                    // inside glass past the critical angle
    EXPECT_LT(fresnelSchlick(0.95f, 1.5f), 0.1f);
}

TEST(Material, GlassRefractsBySnellsLaw) {
    Material m;
    m.type = Material::Type::Glass;
    m.ior = 1.5f;
    const float angle = glm::radians(30.0f);
    const Ray in{{0, 1, 0}, {std::sin(angle), -std::cos(angle), 0}};
    Rng rng(5);
    int refracted = 0;
    for (int i = 0; i < 1000; ++i) {
        Scatter s;
        ASSERT_TRUE(scatter(m, in, floorHit(), rng, s));
        if (s.ray.d.y < 0.0f) {
            ++refracted;
            EXPECT_NEAR(s.ray.d.x, std::sin(angle) / 1.5f, 1e-5f);  // sin(t) = sin(i) / n
            EXPECT_LT(s.ray.o.y, 0.0f);
        }
    }
    EXPECT_NEAR(refracted / 1000.0, 1.0 - fresnelSchlick(std::cos(angle), 1.0f / 1.5f), 0.03);
}

TEST(Material, TotalInternalReflection) {
    Material m;
    m.type = Material::Type::Glass;
    SurfaceHit h = floorHit();
    h.frontFace = false;  // leaving the glass
    const Ray in{{0, 1, 0}, glm::normalize(vec3(1, -0.3f, 0))};  // ~73 degrees: past the 42 degree critical angle
    Rng rng(2);
    for (int i = 0; i < 100; ++i) {
        Scatter s;
        ASSERT_TRUE(scatter(m, in, h, rng, s));
        EXPECT_GT(s.ray.d.y, 0.0f);
    }
}

TEST(Material, LightsDoNotScatter) {
    Material m;
    m.type = Material::Type::Light;
    Rng rng(1);
    Scatter s;
    EXPECT_FALSE(scatter(m, kDown, floorHit(), rng, s));
}
