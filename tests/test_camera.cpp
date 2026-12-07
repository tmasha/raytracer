#include "rt/camera.h"

#include <gtest/gtest.h>

using namespace rt;

TEST(Camera, CentreRayLooksAtTarget) {
    Camera c;
    c.position = {1, 2, 3};
    c.target = {1, 2, -7};
    ASSERT_TRUE(c.prepare(101, 51));
    const Ray r = c.ray(50.5f, 25.5f);
    EXPECT_EQ(r.o, c.position);
    EXPECT_NEAR(r.d.z, -1.0f, 1e-6f);
}

TEST(Camera, ImageOrientationAndFieldOfView) {
    Camera c;
    c.position = {0, 0, 0};
    c.target = {0, 0, -1};
    c.fovDegrees = 90.0f;
    ASSERT_TRUE(c.prepare(200, 100));
    const Ray topLeft = c.ray(0, 0);
    EXPECT_LT(topLeft.d.x, 0.0f);
    EXPECT_GT(topLeft.d.y, 0.0f);
    const Ray top = c.ray(100, 0);  // top edge centre: 45 degrees up
    EXPECT_NEAR(top.d.y / -top.d.z, 1.0f, 1e-5f);
    const Ray right = c.ray(200, 50);  // aspect 2: tan = 2
    EXPECT_NEAR(right.d.x / -right.d.z, 2.0f, 1e-5f);
}

TEST(Camera, DepthOfFieldRaysMeetAtFocusDistance) {
    Camera c;
    c.position = {0, 0, 0};
    c.target = {0, 0, -1};
    c.aperture = 0.5f;
    c.focusDistance = 4.0f;
    ASSERT_TRUE(c.prepare(64, 64));
    Rng rng(3);
    const Ray pinhole = c.ray(10.0f, 20.0f, vec2(0.5f));
    const vec3 focusPoint = pinhole.at(4.0f / -pinhole.d.z);
    for (int i = 0; i < 50; ++i) {
        const Ray r = c.ray(10.0f, 20.0f, rng.next2());
        const vec3 p = r.at((4.0f - (-r.o.z)) / -r.d.z);
        EXPECT_NEAR(glm::length(p - focusPoint), 0.0f, 1e-4f);
    }
}

TEST(Camera, RejectsDegenerateSetups) {
    Camera c;
    c.up = glm::normalize(c.target - c.position);
    EXPECT_FALSE(c.prepare(10, 10));
    Camera d;
    d.target = d.position;
    EXPECT_FALSE(d.prepare(10, 10));
    Camera e;
    EXPECT_FALSE(e.prepare(0, 10));
}
