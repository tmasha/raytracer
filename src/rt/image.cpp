#include "rt/image.h"

#include "stb_image_write.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <string>

namespace rt {

float acesFilm(float x) {
    // Krzysztof Narkowicz's fit of the ACES reference rendering transform.
    x = std::max(0.0f, x);
    return std::clamp((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f), 0.0f, 1.0f);
}

float linearToSrgb(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x <= 0.0031308f ? 12.92f * x : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
}

std::vector<unsigned char> Image::toDisplay(float exposure) const {
    std::vector<unsigned char> out;
    out.reserve(px_.size() * 3);
    for (const vec3& p : px_) {
        for (int c = 0; c < 3; ++c) {
            const float v = std::isfinite(p[c]) ? p[c] * exposure : 0.0f;
            out.push_back(static_cast<unsigned char>(std::lround(linearToSrgb(acesFilm(v)) * 255.0f)));
        }
    }
    return out;
}

void Image::save(const std::filesystem::path& path, float exposure) const {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::string file = path.string();
    bool ok = false;

    if (ext == ".hdr") {
        std::vector<float> data;
        data.reserve(px_.size() * 3);
        for (const vec3& p : px_)
            for (int c = 0; c < 3; ++c) data.push_back(p[c] * exposure);
        ok = stbi_write_hdr(file.c_str(), w_, h_, 3, data.data()) != 0;
    } else if (ext == ".png") {
        const auto rgb = toDisplay(exposure);
        ok = stbi_write_png(file.c_str(), w_, h_, 3, rgb.data(), w_ * 3) != 0;
    } else if (ext == ".ppm") {
        const auto rgb = toDisplay(exposure);
        std::ofstream f(path, std::ios::binary);
        f << "P6\n" << w_ << " " << h_ << "\n255\n";
        f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        ok = static_cast<bool>(f);
    } else {
        throw std::runtime_error("unsupported output format '" + ext + "' (use .png, .ppm or .hdr)");
    }
    if (!ok) throw std::runtime_error("could not write " + file);
}

}  // namespace rt
