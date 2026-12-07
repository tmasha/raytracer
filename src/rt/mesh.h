#pragma once

#include "rt/primitives.h"

#include <filesystem>
#include <istream>
#include <vector>

namespace rt {

// How to place a loaded model in the scene. Applied in this order: optional fit to `size`
// (the model is centred on the origin with its lowest point at y = 0 and uniformly scaled so its
// largest dimension equals `size`), then scale, rotation (degrees about x, then y, then z), translation.
struct Placement {
    float size = 0.0f;  // 0 = keep the model's own size
    float scale = 1.0f;
    vec3 rotateDegrees{0.0f};
    vec3 translate{0.0f};
};

struct MeshOptions {
    Placement placement;
    bool smooth = true;  // interpolate vertex normals (from the file, or averaged from the faces)
    MaterialId material = 0;
};

// Rotates v by `degrees` about x, then y, then z.
vec3 rotateXYZ(const vec3& v, const vec3& degrees);

// Reads triangles from Wavefront OBJ data. Supports v/vn/f (any of the index forms, negative indices
// and polygons, which are split into fans); other statements are ignored.
// Throws std::runtime_error with a line number on malformed input.
std::vector<Triangle> parseObj(std::istream& in, const MeshOptions& options, const std::string& sourceName = "<obj>");
std::vector<Triangle> loadObj(const std::filesystem::path& path, const MeshOptions& options);

}  // namespace rt
