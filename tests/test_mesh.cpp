#include "rt/mesh.h"

#include <gtest/gtest.h>

#include <sstream>

using namespace rt;

namespace {
std::vector<Triangle> parse(const std::string& text, MeshOptions opts = {}) {
    std::istringstream in(text);
    return parseObj(in, opts, "test.obj");
}
std::string errorFor(const std::string& text) {
    try {
        parse(text);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "<no error>";
}
}  // namespace

TEST(Obj, ParsesAllIndexFormsAndPolygons) {
    const auto tris = parse(R"(
        # a unit square as one quad face plus a triangle using every index style
        v 0 0 0
        v 1 0 0
        v 1 1 0
        v 0 1 0
        vt 0 0
        vn 0 0 1
        f 1 2 3 4
        f 1/1 2/1/1 -2//1
        o ignored
        usemtl ignored
    )");
    ASSERT_EQ(tris.size(), 3u);  // quad -> 2 triangles, plus 1
    EXPECT_EQ(tris[0].p0, vec3(0, 0, 0));
    EXPECT_EQ(tris[1].p2, vec3(0, 1, 0));
    EXPECT_EQ(tris[2].p2, vec3(1, 1, 0));  // -2 = second-to-last vertex
}

TEST(Obj, Errors) {
    EXPECT_EQ(errorFor("v 0 0 0\nf 1 2 3"), "test.obj:2: index 2 is out of range");
    EXPECT_EQ(errorFor("v 0 0\n"), "test.obj:1: expected three numbers after 'v'");
    EXPECT_EQ(errorFor("v 0 0 0\nv 1 0 0\nf 1 2"), "test.obj:3: a face needs at least 3 vertices");
    EXPECT_EQ(errorFor("v 0 0 0\nf a b c"), "test.obj:2: bad face vertex 'a'");
    EXPECT_EQ(errorFor("v 0 0 0\n"), "test.obj: no faces found");
    EXPECT_THROW(loadObj("does/not/exist.obj", {}), std::runtime_error);
}

TEST(Obj, SmoothNormalsAreAveragedAcrossFaces) {
    // Two faces meeting at a 90 degree ridge along the edge (0,0,0)-(0,1,0).
    MeshOptions opts;
    opts.smooth = true;
    const auto tris = parse("v 0 0 0\nv 0 1 0\nv 1 0 1\nv -1 0 1\nf 1 3 2\nf 1 2 4\n", opts);
    ASSERT_EQ(tris.size(), 2u);
    ASSERT_TRUE(tris[0].smooth);
    // The shared vertices get the average of both face normals, which bisects the ridge.
    const vec3 shared = tris[0].n0;
    EXPECT_NEAR(glm::length(shared), 1.0f, 1e-5f);
    EXPECT_NEAR(shared.x, 0.0f, 1e-5f);
    EXPECT_EQ(tris[1].n0, shared);

    opts.smooth = false;
    EXPECT_FALSE(parse("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", opts)[0].smooth);
}

TEST(Obj, PlacementFitsScalesRotatesAndMoves) {
    MeshOptions opts;
    opts.placement.size = 2.0f;                     // largest dimension (4) -> 2: scale 0.5
    opts.placement.rotateDegrees = vec3(0, 90, 0);  // +x -> -z
    opts.placement.translate = vec3(10, 0, 0);
    const auto tris = parse("v 3 5 0\nv 7 5 0\nv 7 6 0\nf 1 2 3\n", opts);
    // Fitting centres x/z on the origin and puts the lowest point at y = 0.
    EXPECT_NEAR(tris[0].p0.x, 10.0f, 1e-5f);
    EXPECT_NEAR(tris[0].p0.y, 0.0f, 1e-5f);
    EXPECT_NEAR(tris[0].p0.z, 1.0f, 1e-5f);
    EXPECT_NEAR(tris[0].p1.z, -1.0f, 1e-5f);
    EXPECT_NEAR(tris[0].p2.y, 0.5f, 1e-5f);
}

TEST(Obj, LoadsSpot) {
    const auto tris = loadObj(std::filesystem::path(RT_SOURCE_DIR) / "models" / "spot.obj", {});
    EXPECT_EQ(tris.size(), 5856u);
}
