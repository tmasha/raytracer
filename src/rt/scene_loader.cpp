#include "rt/scene_loader.h"

#include "rt/mesh.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <set>
#include <sstream>

namespace rt {
namespace {

using json = nlohmann::json;

// A JSON value together with its location, so every error message can say where it happened.
class Node {
public:
    Node(const json& value, std::string path, const std::string& source) : v_(value), path_(std::move(path)), source_(source) {}

    [[noreturn]] void fail(const std::string& message) const {
        throw SceneError(source_ + ": " + (path_.empty() ? "" : path_ + ": ") + message);
    }

    const json& raw() const { return v_; }
    bool has(const char* key) const { return v_.contains(key); }
    Node operator[](const char* key) const {
        if (!v_.contains(key)) fail(std::string("missing required property '") + key + "'");
        return Node(v_.at(key), path_.empty() ? key : path_ + "." + key, source_);
    }

    // Rejects unknown keys so that typos are reported instead of silently ignored.
    void allowOnly(std::initializer_list<const char*> keys) const {
        if (!v_.is_object()) fail("expected an object");
        for (const auto& [k, _] : v_.items()) {
            bool known = false;
            for (const char* allowed : keys) known = known || k == allowed;
            if (!known) fail("unknown property '" + k + "'");
        }
    }

    float number() const {
        if (!v_.is_number()) fail("expected a number");
        return v_.get<float>();
    }
    float positive() const {
        const float f = number();
        if (!(f > 0.0f)) fail("must be positive");
        return f;
    }
    int positiveInt() const {
        if (!v_.is_number_integer() || v_.get<long long>() <= 0) fail("expected a positive whole number");
        return v_.get<int>();
    }
    std::string text() const {
        if (!v_.is_string()) fail("expected a string");
        return v_.get<std::string>();
    }
    bool boolean() const {
        if (!v_.is_boolean()) fail("expected true or false");
        return v_.get<bool>();
    }
    // [x, y, z]; colours may also be a single number for grey.
    vec3 vector(bool allowScalar = false) const {
        if (allowScalar && v_.is_number()) return vec3(v_.get<float>());
        if (!v_.is_array() || v_.size() != 3 || !v_[0].is_number() || !v_[1].is_number() || !v_[2].is_number()) {
            fail(allowScalar ? "expected [r, g, b] or a single number" : "expected [x, y, z]");
        }
        return {v_[0].get<float>(), v_[1].get<float>(), v_[2].get<float>()};
    }
    vec3 color() const {
        const vec3 c = vector(true);
        if (c.x < 0.0f || c.y < 0.0f || c.z < 0.0f) fail("colours cannot be negative");
        return c;
    }

    template <typename F>
    void forEach(F&& f) const {
        if (!v_.is_array()) fail("expected a list");
        for (std::size_t i = 0; i < v_.size(); ++i) f(Node(v_[i], path_ + "[" + std::to_string(i) + "]", source_));
    }
    template <typename F>
    void forEachMember(F&& f) const {
        if (!v_.is_object()) fail("expected an object");
        for (const auto& [k, value] : v_.items()) f(k, Node(value, path_ + "." + k, source_));
    }

private:
    const json& v_;
    std::string path_;
    const std::string& source_;
};

Material parseMaterial(const std::string& name, const Node& n) {
    Material m;
    m.name = name;
    const std::string type = n["type"].text();
    if (type == "diffuse") {
        n.allowOnly({"type", "color"});
    } else if (type == "metal") {
        n.allowOnly({"type", "color", "roughness"});
        m.type = Material::Type::Metal;
        if (n.has("roughness")) {
            m.roughness = n["roughness"].number();
            if (m.roughness < 0.0f || m.roughness > 1.0f) n["roughness"].fail("must be between 0 and 1");
        }
    } else if (type == "glass") {
        n.allowOnly({"type", "color", "ior"});
        m.type = Material::Type::Glass;
        m.color = vec3(1.0f);
        if (n.has("ior")) m.ior = n["ior"].positive();
    } else if (type == "light") {
        n.allowOnly({"type", "color", "intensity"});
        m.type = Material::Type::Light;
        const vec3 c = n.has("color") ? n["color"].color() : vec3(1.0f);
        m.emission = c * (n.has("intensity") ? n["intensity"].positive() : 1.0f);
        return m;
    } else {
        n["type"].fail("unknown material type '" + type + "' (expected diffuse, metal, glass or light)");
    }
    if (n.has("color")) m.color = n["color"].color();
    return m;
}

Placement parsePlacement(const Node& n) {
    Placement p;
    if (n.has("size")) p.size = n["size"].positive();
    if (n.has("scale")) p.scale = n["scale"].positive();
    if (n.has("rotate")) p.rotateDegrees = n["rotate"].vector();
    if (n.has("position")) p.translate = n["position"].vector();
    return p;
}

// An axis-aligned box made of six outward-facing quads, optionally rotated about its centre.
void addBox(Scene& scene, const vec3& lo, const vec3& hi, const vec3& rotateDegrees, MaterialId material) {
    const vec3 c = 0.5f * (lo + hi);
    const vec3 s = hi - lo;
    auto rot = [&](const vec3& v) { return rotateXYZ(v, rotateDegrees); };
    auto face = [&](vec3 corner, vec3 u, vec3 v) {
        scene.quads.push_back({rot(corner - c) + c, rot(u), rot(v), material});
    };
    const vec3 dx(s.x, 0, 0), dy(0, s.y, 0), dz(0, 0, s.z);
    // Edge order makes every normal (cross(u, v)) point out of the box.
    face(lo, dx, dz);       // bottom (-y)
    face(lo + dy, dz, dx);  // top (+y)
    face(lo, dy, dx);       // back (-z)
    face(lo + dz, dx, dy);  // front (+z)
    face(lo, dz, dy);       // left (-x)
    face(lo + dx, dy, dz);  // right (+x)
}

void parseObject(Scene& scene, const Node& n, const std::filesystem::path& baseDir) {
    const std::string type = n["type"].text();
    const Node matNode = n["material"];
    MaterialId material;
    try {
        material = scene.findMaterial(matNode.text());
    } catch (const std::out_of_range&) {
        matNode.fail("no material named '" + matNode.text() + "' in \"materials\"");
    }

    if (type == "sphere") {
        n.allowOnly({"type", "material", "center", "radius"});
        scene.spheres.push_back({n["center"].vector(), n["radius"].positive(), material});
    } else if (type == "quad") {
        n.allowOnly({"type", "material", "corner", "u", "v"});
        Quad q{n["corner"].vector(), n["u"].vector(), n["v"].vector(), material};
        if (!(q.area() > 0.0f)) n.fail("'u' and 'v' must not be parallel");
        scene.quads.push_back(q);
    } else if (type == "box") {
        n.allowOnly({"type", "material", "min", "max", "rotate"});
        const vec3 lo = n["min"].vector(), hi = n["max"].vector();
        if (!(hi.x > lo.x && hi.y > lo.y && hi.z > lo.z)) n["max"].fail("must be greater than 'min' on every axis");
        addBox(scene, lo, hi, n.has("rotate") ? n["rotate"].vector() : vec3(0.0f), material);
    } else if (type == "mesh") {
        n.allowOnly({"type", "material", "file", "size", "scale", "rotate", "position", "smooth"});
        if (scene.materials[material].type == Material::Type::Light) n.fail("meshes cannot be lights");
        MeshOptions opts;
        opts.placement = parsePlacement(n);
        opts.smooth = n.has("smooth") ? n["smooth"].boolean() : true;
        opts.material = material;
        std::filesystem::path file = n["file"].text();
        if (file.is_relative()) file = baseDir / file;
        try {
            auto tris = loadObj(file, opts);
            scene.triangles.insert(scene.triangles.end(), tris.begin(), tris.end());
        } catch (const std::runtime_error& e) {
            n["file"].fail(e.what());
        }
    } else {
        n["type"].fail("unknown object type '" + type + "' (expected sphere, quad, box or mesh)");
    }
}

}  // namespace

Scene parseScene(const std::string& text, const std::filesystem::path& baseDir, const std::string& source) {
    json doc;
    try {
        doc = json::parse(text, nullptr, true, /*ignore_comments=*/true);
    } catch (const json::parse_error& e) {
        throw SceneError(source + ": invalid JSON: " + e.what());
    }
    const Node root(doc, "", source);
    root.allowOnly({"camera", "render", "sky", "materials", "objects"});
    Scene scene;

    if (root.has("render")) {
        const Node r = root["render"];
        r.allowOnly({"width", "height", "samples", "max_bounces", "exposure", "clamp", "seed"});
        RenderSettings& s = scene.settings;
        if (r.has("width")) s.width = r["width"].positiveInt();
        if (r.has("height")) s.height = r["height"].positiveInt();
        if (r.has("samples")) s.samples = r["samples"].positiveInt();
        if (r.has("max_bounces")) s.maxBounces = r["max_bounces"].positiveInt();
        if (r.has("exposure")) s.exposure = r["exposure"].positive();
        if (r.has("clamp")) s.clamp = r["clamp"].number();
        if (r.has("seed")) s.seed = static_cast<std::uint32_t>(r["seed"].positiveInt());
    }

    if (root.has("camera")) {
        const Node c = root["camera"];
        c.allowOnly({"position", "target", "up", "fov", "aperture", "focus_distance"});
        Camera& cam = scene.camera;
        if (c.has("position")) cam.position = c["position"].vector();
        if (c.has("target")) cam.target = c["target"].vector();
        if (c.has("up")) cam.up = c["up"].vector();
        if (c.has("fov")) cam.fovDegrees = c["fov"].positive();
        if (c.has("aperture")) cam.aperture = c["aperture"].number();
        if (c.has("focus_distance")) cam.focusDistance = c["focus_distance"].positive();
    }

    if (root.has("sky")) {
        const Node s = root["sky"];
        if (s.raw().is_object()) {
            s.allowOnly({"zenith", "horizon", "ground"});
            const vec3 h = s.has("horizon") ? s["horizon"].color() : vec3(0.0f);
            scene.sky = {s.has("zenith") ? s["zenith"].color() : h, h, s.has("ground") ? s["ground"].color() : h};
        } else {
            const vec3 c = s.color();
            scene.sky = {c, c, c};
        }
    }

    root["materials"].forEachMember([&](const std::string& name, const Node& m) {
        scene.addMaterial(parseMaterial(name, m));
    });
    root["objects"].forEach([&](const Node& o) { parseObject(scene, o, baseDir); });
    if (scene.primitiveCount() == 0) root["objects"].fail("the scene has no objects");

    if (!Camera(scene.camera).prepare(scene.settings.width, scene.settings.height)) {
        throw SceneError(source + ": camera: position and target must differ, 'up' must not be parallel to the "
                                  "view direction, and fov must be between 0 and 180");
    }
    scene.prepare();
    return scene;
}

Scene loadScene(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw SceneError(path.string() + ": cannot open scene file");
    std::stringstream buffer;
    buffer << in.rdbuf();
    return parseScene(buffer.str(), path.parent_path(), path.string());
}

}  // namespace rt
