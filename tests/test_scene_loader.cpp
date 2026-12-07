#include "rt/scene_loader.h"

#include <gtest/gtest.h>

using namespace rt;

namespace {

const std::filesystem::path kRoot = RT_SOURCE_DIR;

Scene parse(const std::string& json) { return parseScene(json, kRoot, "test.json"); }

std::string errorFor(const std::string& json) {
    try {
        parse(json);
    } catch (const SceneError& e) {
        return e.what();
    }
    return "<no error>";
}

// Wraps objects in a minimal valid scene.
std::string withObjects(const std::string& objects, const std::string& extra = "") {
    return R"({ "materials": { "m": { "type": "diffuse" } }, "objects": [ )" + objects + " ] " + extra + "}";
}

}  // namespace

TEST(SceneLoader, ParsesEverything) {
    const Scene s = parse(R"({
        // comments are allowed
        "render": { "width": 320, "height": 200, "samples": 8, "max_bounces": 5, "exposure": 1.5, "clamp": 0, "seed": 3 },
        "camera": { "position": [0, 1, 5], "target": [0, 1, 0], "up": [0, 1, 0], "fov": 50, "aperture": 0.1, "focus_distance": 5 },
        "sky": { "zenith": [0, 0, 1], "horizon": 0.5 },
        "materials": {
            "a": { "type": "diffuse", "color": [1, 0, 0] },
            "b": { "type": "metal", "color": 0.9, "roughness": 0.2 },
            "c": { "type": "glass", "ior": 1.33 },
            "d": { "type": "light", "color": [1, 1, 0], "intensity": 4 }
        },
        "objects": [
            { "type": "sphere", "center": [0, 1, 0], "radius": 1, "material": "a" },
            { "type": "quad", "corner": [0, 3, 0], "u": [1, 0, 0], "v": [0, 0, 1], "material": "d" },
            { "type": "box", "min": [-1, 0, -1], "max": [1, 1, 1], "rotate": [0, 45, 0], "material": "b" },
            { "type": "mesh", "file": "models/spot.obj", "size": 1, "position": [2, 0, 0], "material": "c", "smooth": false }
        ]
    })");
    EXPECT_EQ(s.settings.width, 320);
    EXPECT_EQ(s.settings.samples, 8);
    EXPECT_FLOAT_EQ(s.settings.clamp, 0.0f);
    EXPECT_FLOAT_EQ(s.camera.fovDegrees, 50.0f);
    EXPECT_EQ(s.sky.zenith, vec3(0, 0, 1));
    EXPECT_EQ(s.sky.ground, vec3(0.5f));  // defaults to the horizon colour
    ASSERT_EQ(s.materials.size(), 4u);
    EXPECT_EQ(s.materials[3].emission, vec3(4, 4, 0));
    EXPECT_FLOAT_EQ(s.materials[1].roughness, 0.2f);
    EXPECT_EQ(s.spheres.size(), 1u);
    EXPECT_EQ(s.quads.size(), 1u + 6u);  // the box is six quads
    EXPECT_EQ(s.triangles.size(), 5856u);
    EXPECT_FALSE(s.triangles[0].smooth);
    EXPECT_TRUE(s.hasLights());
}

TEST(SceneLoader, BoxFacesPointOutward) {
    const Scene s = parse(withObjects(R"({ "type": "box", "min": [0, 0, 0], "max": [1, 2, 3], "material": "m" })"));
    for (const Quad& q : s.quads) {
        const vec3 faceCentre = q.corner + 0.5f * (q.u + q.v);
        EXPECT_GT(glm::dot(q.normal(), faceCentre - vec3(0.5f, 1.0f, 1.5f)), 0.0f);
    }
}

TEST(SceneLoader, BundledScenesLoad) {
    for (const char* name : {"cornell.json", "spot.json", "materials.json"}) {
        SCOPED_TRACE(name);
        const Scene s = loadScene(kRoot / "scenes" / name);
        EXPECT_GT(s.primitiveCount(), 0u);
    }
}

TEST(SceneLoader, ErrorsSayWhereTheProblemIs) {
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0, 0], "radius": -1, "material": "m" })")),
              "test.json: objects[0].radius: must be positive");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "centre": [0, 0, 0], "radius": 1, "material": "m" })")),
              "test.json: objects[0]: unknown property 'centre'");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0], "radius": 1, "material": "m" })")),
              "test.json: objects[0].center: expected [x, y, z]");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "cone", "material": "m" })")),
              "test.json: objects[0].type: unknown object type 'cone' (expected sphere, quad, box or mesh)");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0, 0], "radius": 1, "material": "x" })")),
              "test.json: objects[0].material: no material named 'x' in \"materials\"");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0, 0], "radius": 1 })")),
              "test.json: objects[0]: missing required property 'material'");
    EXPECT_EQ(errorFor(R"({ "materials": { "m": { "type": "plastic" } }, "objects": [] })"),
              "test.json: materials.m.type: unknown material type 'plastic' (expected diffuse, metal, glass or light)");
    EXPECT_EQ(errorFor(R"({ "materials": {}, "objects": [] })"), "test.json: objects: the scene has no objects");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0, 0], "radius": 1, "material": "m" })",
                                   R"(, "camera": { "position": [0, 0, 0], "target": [0, 0, 0] })")),
              "test.json: camera: position and target must differ, 'up' must not be parallel to the view direction, "
              "and fov must be between 0 and 180");
    EXPECT_EQ(errorFor(withObjects(R"({ "type": "sphere", "center": [0, 0, 0], "radius": 1, "material": "m" })",
                                   R"(, "render": { "samples": 2.5 })")),
              "test.json: render.samples: expected a positive whole number");
    EXPECT_NE(errorFor("{ not json").find("test.json: invalid JSON"), std::string::npos);
    EXPECT_NE(errorFor(withObjects(R"({ "type": "mesh", "file": "nope.obj", "material": "m" })"))
                  .find("test.json: objects[0].file: cannot open model file"),
              std::string::npos);
}

TEST(SceneLoader, MissingFile) { EXPECT_THROW(loadScene("no/such/scene.json"), SceneError); }
