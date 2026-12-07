#include "rt/primitives.h"

#include <gtest/gtest.h>

using namespace rt;

TEST(Sphere, NearestHitFromOutside) {
    Sphere s{{0, 0, 0}, 1.0f, 7};
    SurfaceHit h;
    ASSERT_TRUE(s.intersect({{0, 0, 5}, {0, 0, -1}}, 0.0f, kInf, h));
    EXPECT_FLOAT_EQ(h.t, 4.0f);
    EXPECT_TRUE(h.frontFace);
    EXPECT_FLOAT_EQ(h.normal.z, 1.0f);
    EXPECT_EQ(h.material, 7u);
}

TEST(Sphere, FromInsideNormalFacesRay) {
    Sphere s{{0, 0, 0}, 2.0f, 0};
    SurfaceHit h;
    ASSERT_TRUE(s.intersect({{0, 0, 0}, {1, 0, 0}}, 0.0f, kInf, h));
    EXPECT_FLOAT_EQ(h.t, 2.0f);
    EXPECT_FALSE(h.frontFace);
    EXPECT_FLOAT_EQ(h.normal.x, -1.0f);  // flipped toward the ray
}

TEST(Sphere, MissesAndRespectsInterval) {
    Sphere s{{0, 0, 0}, 1.0f, 0};
    SurfaceHit h;
    EXPECT_FALSE(s.intersect({{2, 0, 5}, {0, 0, -1}}, 0.0f, kInf, h));
    EXPECT_FALSE(s.intersect({{0, 0, 5}, {0, 0, 1}}, 0.0f, kInf, h));
    EXPECT_FALSE(s.intersect({{0, 0, 5}, {0, 0, -1}}, 0.0f, 3.9f, h));
}

TEST(Sphere, AccurateWhenFarAway) {
    Sphere s{{0, 0, -10000}, 1.0f, 0};
    SurfaceHit h;
    ASSERT_TRUE(s.intersect({{0, 0.5f, 0}, {0, 0, -1}}, 0.0f, kInf, h));
    EXPECT_NEAR(glm::length(h.p - vec3(0, 0, -10000)), 1.0f, 1e-3f);
}

TEST(Quad, HitsInsideMissesOutside) {
    Quad q{{-1, 0, -1}, {2, 0, 0}, {0, 0, 2}, 0};  // normal = cross(x, z) = -y
    SurfaceHit h;
    ASSERT_TRUE(q.intersect({{0.5f, 3, 0.5f}, {0, -1, 0}}, 0.0f, kInf, h));
    EXPECT_FLOAT_EQ(h.t, 3.0f);
    EXPECT_FALSE(h.frontFace);  // ray comes from +y, the quad faces -y
    EXPECT_FLOAT_EQ(h.normal.y, 1.0f);
    EXPECT_FALSE(q.intersect({{1.5f, 3, 0}, {0, -1, 0}}, 0.0f, kInf, h));
    EXPECT_FALSE(q.intersect({{0, 3, 0}, {1, 0, 0}}, 0.0f, kInf, h));  // parallel
    EXPECT_FLOAT_EQ(q.area(), 4.0f);
}

TEST(Quad, FlatBoundsHaveVolume) {
    Quad q{{0, 0, 0}, {1, 0, 0}, {0, 0, 1}, 0};
    const AABB b = q.bounds();
    EXPECT_GT(b.hi.y, b.lo.y);
}

TEST(Triangle, HitBarycentricNormalInterpolation) {
    Triangle t;
    t.p0 = {0, 0, 0};
    t.p1 = {1, 0, 0};
    t.p2 = {0, 1, 0};
    t.n0 = glm::normalize(vec3(-1, 0, 1));
    t.n1 = glm::normalize(vec3(1, 0, 1));
    t.n2 = glm::normalize(vec3(0, 0, 1));
    SurfaceHit h;
    ASSERT_TRUE(t.intersect({{0.2f, 0.2f, 1}, {0, 0, -1}}, 0.0f, kInf, h));
    EXPECT_FLOAT_EQ(h.t, 1.0f);
    EXPECT_EQ(h.normal, vec3(0, 0, 1));  // flat by default

    t.smooth = true;
    ASSERT_TRUE(t.intersect({{0.5f, 0.0f, 1}, {0, 0, -1}}, 0.0f, kInf, h));  // midpoint of p0-p1
    EXPECT_NEAR(h.normal.x, 0.0f, 1e-5f);
    ASSERT_TRUE(t.intersect({{0.9f, 0.05f, 1}, {0, 0, -1}}, 0.0f, kInf, h));  // near p1
    EXPECT_GT(h.normal.x, 0.5f);
}

TEST(Triangle, MissesAndBackFace) {
    Triangle t;
    t.p0 = {0, 0, 0};
    t.p1 = {1, 0, 0};
    t.p2 = {0, 1, 0};
    SurfaceHit h;
    EXPECT_FALSE(t.intersect({{0.8f, 0.8f, 1}, {0, 0, -1}}, 0.0f, kInf, h));
    ASSERT_TRUE(t.intersect({{0.2f, 0.2f, -1}, {0, 0, 1}}, 0.0f, kInf, h));
    EXPECT_FALSE(h.frontFace);
    EXPECT_FLOAT_EQ(h.geometricNormal.z, -1.0f);
}

TEST(AABB, SlabTestHandlesAxisAlignedRays) {
    AABB b{{-1, -1, -1}, {1, 1, 1}};
    auto hits = [&](Ray r) { return b.hit(r, 1.0f / r.d, 0.0f, kInf); };
    EXPECT_TRUE(hits({{0, 0, 5}, {0, 0, -1}}));
    EXPECT_TRUE(hits({{1, 0, 5}, {0, 0, -1}}));  // on a slab boundary: 0 * inf = NaN
    EXPECT_FALSE(hits({{0, 0, 5}, {0, 0, 1}}));
    EXPECT_FALSE(hits({{3, 0, 5}, {0, 0, -1}}));
}
