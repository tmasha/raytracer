#include "rt/scene.h"

#include <gtest/gtest.h>

using namespace rt;

namespace {

// A messy mix of primitives: overlapping spheres, random quads and random triangles.
Scene randomScene(int n, std::uint64_t seed) {
    Scene s;
    s.addMaterial(Material{});
    Rng rng(seed);
    auto point = [&] { return vec3(rng.next(), rng.next(), rng.next()) * 10.0f - 5.0f; };
    for (int i = 0; i < n; ++i) {
        s.spheres.push_back({point(), 0.05f + rng.next() * 0.6f, 0});
        s.quads.push_back({point(), (point() * 0.1f), (point() * 0.1f), 0});
        Triangle t;
        t.p0 = point();
        t.p1 = t.p0 + point() * 0.2f;
        t.p2 = t.p0 + point() * 0.2f;
        s.triangles.push_back(t);
    }
    s.prepare();
    return s;
}

bool bruteForce(const Scene& s, const Ray& r, SurfaceHit& best) {
    bool any = false;
    float tMax = kInf;
    auto test = [&](const auto& prim) {
        SurfaceHit h;
        if (prim.intersect(r, 0.0f, tMax, h)) {
            tMax = h.t;
            best = h;
            any = true;
        }
    };
    for (const auto& p : s.spheres) test(p);
    for (const auto& p : s.quads) test(p);
    for (const auto& p : s.triangles) test(p);
    return any;
}

}  // namespace

TEST(Bvh, MatchesBruteForce) {
    const Scene s = randomScene(400, 7);
    Rng rng(99);
    int hits = 0;
    for (int i = 0; i < 5000; ++i) {
        Ray r{sampleSphere(rng.next2()) * 12.0f, vec3(0)};
        r.d = glm::normalize(vec3(rng.next(), rng.next(), rng.next()) * 8.0f - 4.0f - r.o);
        SurfaceHit expected, actual;
        const bool e = bruteForce(s, r, expected);
        ASSERT_EQ(s.intersect(r, 0.0f, kInf, actual), e) << "ray " << i;
        ASSERT_EQ(s.occluded(r, 0.0f, kInf), e) << "ray " << i;
        if (e) {
            ++hits;
            ASSERT_FLOAT_EQ(actual.t, expected.t) << "ray " << i;
        }
    }
    EXPECT_GT(hits, 2000);
}

TEST(Bvh, AxisAlignedRaysMatchBruteForce) {
    const Scene s = randomScene(200, 3);
    for (int i = 0; i < 40; ++i)
        for (int j = 0; j < 40; ++j)
            for (const vec3 d : {vec3(0, 0, -1), vec3(1, 0, 0), vec3(0, -1, 0)}) {
                const vec3 o = vec3(i / 4.0f - 5.0f, j / 4.0f - 5.0f, i / 4.0f - 5.0f) - 10.0f * d;
                SurfaceHit expected, actual;
                const bool e = bruteForce(s, {o, d}, expected);
                ASSERT_EQ(s.intersect({o, d}, 0.0f, kInf, actual), e);
                if (e) {
                    ASSERT_FLOAT_EQ(actual.t, expected.t);
                }
            }
}

TEST(Bvh, OccludedRespectsMaxDistance) {
    Scene s;
    s.addMaterial(Material{});
    s.spheres.push_back({{0, 0, -5}, 1.0f, 0});
    s.prepare();
    EXPECT_TRUE(s.occluded({{0, 0, 0}, {0, 0, -1}}, 0.0f, 10.0f));
    EXPECT_FALSE(s.occluded({{0, 0, 0}, {0, 0, -1}}, 0.0f, 3.0f));
}

TEST(Bvh, ShallowForLargeInputAndDegenerateInput) {
    const Scene s = randomScene(3000, 1);
    EXPECT_LT(s.bvh().stats().depth, 40);

    // Thousands of identical boxes cannot be split by position; the build must still finish.
    Bvh bvh;
    bvh.build(std::vector<AABB>(5000, AABB{{0, 0, 0}, {1, 1, 1}}));
    EXPECT_LE(bvh.stats().depth, 61);
    float tMax = kInf;
    int visited = 0;
    bvh.traverse<false>({{0.5f, 0.5f, 5}, {0, 0, -1}}, 0.0f, tMax, [&](std::uint32_t, float&) {
        ++visited;
        return false;
    });
    EXPECT_EQ(visited, 5000);
}

TEST(Bvh, EmptyScene) {
    Bvh bvh;
    bvh.build({});
    float tMax = kInf;
    EXPECT_FALSE(bvh.traverse<false>(Ray{}, 0.0f, tMax, [](std::uint32_t, float&) { return true; }));
}
