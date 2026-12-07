#include "rt/mesh.h"

#include <array>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace rt {

vec3 rotateXYZ(const vec3& v, const vec3& degrees) {
    const vec3 r = glm::radians(degrees);
    vec3 out = v;
    auto rotate = [](float& a, float& b, float angle) {
        const float c = std::cos(angle), s = std::sin(angle);
        const float na = c * a - s * b;
        b = s * a + c * b;
        a = na;
    };
    rotate(out.y, out.z, r.x);
    rotate(out.z, out.x, r.y);
    rotate(out.x, out.y, r.z);
    return out;
}

namespace {

struct Corner {
    int position = -1;
    int normal = -1;
};

int resolveIndex(long index, std::size_t count, int line, const std::string& source) {
    // OBJ indices are 1-based; negative indices count back from the most recent element.
    const long resolved = index > 0 ? index - 1 : static_cast<long>(count) + index;
    if (index == 0 || resolved < 0 || resolved >= static_cast<long>(count)) {
        throw std::runtime_error(source + ":" + std::to_string(line) + ": index " + std::to_string(index) +
                                 " is out of range");
    }
    return static_cast<int>(resolved);
}

}  // namespace

std::vector<Triangle> parseObj(std::istream& in, const MeshOptions& options, const std::string& source) {
    std::vector<vec3> positions, normals;
    std::vector<std::array<Corner, 3>> faces;

    std::string line;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag) || tag[0] == '#') continue;
        auto fail = [&](const std::string& msg) {
            throw std::runtime_error(source + ":" + std::to_string(lineNumber) + ": " + msg);
        };

        if (tag == "v" || tag == "vn") {
            vec3 v;
            if (!(ss >> v.x >> v.y >> v.z)) fail("expected three numbers after '" + tag + "'");
            (tag == "v" ? positions : normals).push_back(v);
        } else if (tag == "f") {
            std::vector<Corner> polygon;
            std::string token;
            while (ss >> token) {
                Corner c;
                // Forms: p, p/t, p//n, p/t/n.
                const auto s1 = token.find('/');
                try {
                    c.position = resolveIndex(std::stol(token.substr(0, s1)), positions.size(), lineNumber, source);
                    if (s1 != std::string::npos) {
                        const auto s2 = token.find('/', s1 + 1);
                        if (s2 != std::string::npos && s2 + 1 < token.size()) {
                            c.normal = resolveIndex(std::stol(token.substr(s2 + 1)), normals.size(), lineNumber, source);
                        }
                    }
                } catch (const std::invalid_argument&) {
                    fail("bad face vertex '" + token + "'");
                }
                polygon.push_back(c);
            }
            if (polygon.size() < 3) fail("a face needs at least 3 vertices");
            for (std::size_t i = 1; i + 1 < polygon.size(); ++i) faces.push_back({polygon[0], polygon[i], polygon[i + 1]});
        }
    }
    if (faces.empty()) throw std::runtime_error(source + ": no faces found");

    // Placement: fit, scale, rotate, translate.
    const Placement& pl = options.placement;
    vec3 shift(0.0f);
    float scale = pl.scale;
    if (pl.size > 0.0f) {
        vec3 lo(kInf), hi(-kInf);
        for (const auto& f : faces)
            for (const auto& c : f) {
                lo = glm::min(lo, positions[c.position]);
                hi = glm::max(hi, positions[c.position]);
            }
        const vec3 extent = hi - lo;
        const float largest = maxComponent(extent);
        shift = -vec3(0.5f * (lo.x + hi.x), lo.y, 0.5f * (lo.z + hi.z));
        if (largest > 0.0f) scale *= pl.size / largest;
    }
    for (auto& p : positions) p = rotateXYZ((p + shift) * scale, pl.rotateDegrees) + pl.translate;
    for (auto& n : normals) n = glm::normalize(rotateXYZ(n, pl.rotateDegrees));

    // Vertex normals: from the file where every corner has one, otherwise area-weighted face averages.
    std::vector<vec3> averaged;
    if (options.smooth) {
        averaged.assign(positions.size(), vec3(0.0f));
        for (const auto& f : faces) {
            const vec3 n = glm::cross(positions[f[1].position] - positions[f[0].position],
                                      positions[f[2].position] - positions[f[0].position]);
            for (const auto& c : f) averaged[c.position] += n;
        }
    }

    std::vector<Triangle> triangles;
    triangles.reserve(faces.size());
    for (const auto& f : faces) {
        Triangle t;
        t.p0 = positions[f[0].position];
        t.p1 = positions[f[1].position];
        t.p2 = positions[f[2].position];
        t.material = options.material;
        if (options.smooth) {
            vec3* out[3] = {&t.n0, &t.n1, &t.n2};
            for (int k = 0; k < 3; ++k) {
                const vec3 n = f[k].normal >= 0 ? normals[f[k].normal] : averaged[f[k].position];
                const float len = glm::length(n);
                *out[k] = len > 0.0f ? n / len : t.faceNormal();
            }
            t.smooth = true;
        }
        triangles.push_back(t);
    }
    return triangles;
}

std::vector<Triangle> loadObj(const std::filesystem::path& path, const MeshOptions& options) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open model file " + path.string());
    return parseObj(in, options, path.string());
}

}  // namespace rt
