// raytracer: renders a JSON scene to an image.

#include "rt/renderer.h"
#include "rt/scene_loader.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

#ifndef RT_VERSION
#define RT_VERSION "dev"
#endif

namespace {

const char* kUsage = R"(Usage: raytracer <scene.json> [options]

Options (each overrides the scene's "render" settings):
  -o, --output FILE     .png, .ppm or .hdr (default: <scene name>.png)
  -s, --size WxH        image size, e.g. 1920x1080
  -n, --samples N       paths per pixel (more = less noise, slower)
  -b, --bounces N       maximum path length
  -e, --exposure X      brightness multiplier before tone mapping
      --seed N          random seed
  -j, --threads N       worker threads (default: all cores)
  -q, --quiet           no progress output
  -h, --help            show this help
  -v, --version         show the version

Example:
  raytracer scenes/cornell.json -s 800x800 -n 256 -o cornell.png
)";

[[noreturn]] void usageError(const std::string& msg) {
    std::cerr << "raytracer: " << msg << "\n\n" << kUsage;
    std::exit(2);
}

int positiveInt(const std::string& s, const std::string& opt) {
    try {
        std::size_t used = 0;
        const long v = std::stol(s, &used);
        if (used == s.size() && v > 0 && v <= 1'000'000) return static_cast<int>(v);
    } catch (const std::exception&) {
    }
    usageError(opt + " expects a positive whole number, got '" + s + "'");
}

float positiveFloat(const std::string& s, const std::string& opt) {
    try {
        std::size_t used = 0;
        const float v = std::stof(s, &used);
        if (used == s.size() && v > 0.0f) return v;
    } catch (const std::exception&) {
    }
    usageError(opt + " expects a positive number, got '" + s + "'");
}

}  // namespace

int main(int argc, char** argv) {
    std::string scenePath, outputPath;
    int width = 0, height = 0, samples = 0, bounces = 0, threads = 0, seed = 0;
    float exposure = 0.0f;
    bool quiet = false;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) usageError(a + " needs a value");
            return argv[++i];
        };
        if (a == "-h" || a == "--help") {
            std::cout << kUsage;
            return 0;
        } else if (a == "-v" || a == "--version") {
            std::cout << "raytracer " << RT_VERSION << "\n";
            return 0;
        } else if (a == "-o" || a == "--output") {
            outputPath = value();
        } else if (a == "-s" || a == "--size") {
            const std::string v = value();
            const auto x = v.find_first_of("xX");
            if (x == std::string::npos) usageError("--size expects WIDTHxHEIGHT, e.g. 1280x720");
            width = positiveInt(v.substr(0, x), a);
            height = positiveInt(v.substr(x + 1), a);
        } else if (a == "-n" || a == "--samples") {
            samples = positiveInt(value(), a);
        } else if (a == "-b" || a == "--bounces") {
            bounces = positiveInt(value(), a);
        } else if (a == "-e" || a == "--exposure") {
            exposure = positiveFloat(value(), a);
        } else if (a == "--seed") {
            seed = positiveInt(value(), a);
        } else if (a == "-j" || a == "--threads") {
            threads = positiveInt(value(), a);
        } else if (a == "-q" || a == "--quiet") {
            quiet = true;
        } else if (!a.empty() && a[0] == '-') {
            usageError("unknown option " + a);
        } else if (scenePath.empty()) {
            scenePath = a;
        } else {
            usageError("only one scene file can be given");
        }
    }
    if (scenePath.empty()) usageError("no scene file given");
    if (outputPath.empty()) outputPath = std::filesystem::path(scenePath).stem().string() + ".png";

    try {
        using Clock = std::chrono::steady_clock;
        const auto t0 = Clock::now();
        rt::Scene scene = rt::loadScene(scenePath);
        auto& st = scene.settings;
        if (width) st.width = width, st.height = height;
        if (samples) st.samples = samples;
        if (bounces) st.maxBounces = bounces;
        if (exposure > 0.0f) st.exposure = exposure;
        if (seed) st.seed = static_cast<std::uint32_t>(seed);
        const auto t1 = Clock::now();

        const int workers = threads ? threads : static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
        if (!quiet) {
            std::cerr << "scene   " << scenePath << ": " << scene.primitiveCount() << " primitives ("
                      << scene.triangles.size() << " triangles), BVH " << scene.bvh().stats().nodes << " nodes, loaded in "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count() << " ms\n"
                      << "render  " << st.width << "x" << st.height << ", " << st.samples << " samples/pixel, "
                      << workers << " threads\n";
        }

        int lastPercent = -1;
        const rt::Image image = rt::render(scene, threads, [&](rt::RenderProgress p) {
            const int percent = 100 * p.tilesDone / p.tilesTotal;
            if (!quiet && percent != lastPercent) {
                lastPercent = percent;
                std::cerr << "\r        " << percent << "% " << std::flush;
            }
        });
        const double seconds = std::chrono::duration<double>(Clock::now() - t1).count();
        image.save(outputPath, st.exposure);

        if (!quiet) {
            const double paths = static_cast<double>(st.width) * st.height * st.samples;
            std::cerr << "\rdone    " << seconds << " s (" << paths / seconds / 1e6 << " M paths/s) -> " << outputPath
                      << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "\nraytracer: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
