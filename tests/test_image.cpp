#include "rt/image.h"

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>

using namespace rt;

namespace {
const std::filesystem::path kOut = RT_TEST_OUTPUT_DIR;
std::string read(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

TEST(Image, ToneMapping) {
    EXPECT_EQ(acesFilm(0.0f), 0.0f);
    EXPECT_LT(acesFilm(100.0f), 1.0001f);
    EXPECT_LT(acesFilm(0.5f), acesFilm(1.0f));
    EXPECT_NEAR(linearToSrgb(0.5f), 0.7354f, 1e-3f);
    EXPECT_NEAR(linearToSrgb(2.0f), 1.0f, 1e-6f);

    Image img(3, 1);
    img.at(0, 0) = vec3(0.0f);
    img.at(1, 0) = vec3(1000.0f);
    img.at(2, 0) = vec3(std::numeric_limits<float>::quiet_NaN());
    const auto rgb = img.toDisplay();
    EXPECT_EQ(rgb[0], 0);
    EXPECT_EQ(rgb[3], 255);
    EXPECT_EQ(rgb[6], 0);  // NaN becomes black
}

TEST(Image, WritesFormats) {
    Image img(4, 2);
    img.at(1, 0) = vec3(0.5f);
    img.save(kOut / "t.ppm");
    EXPECT_EQ(read(kOut / "t.ppm").substr(0, 11), "P6\n4 2\n255\n");
    img.save(kOut / "t.PNG");
    EXPECT_EQ(read(kOut / "t.PNG").substr(0, 8), std::string("\x89PNG\r\n\x1a\n", 8));
    img.save(kOut / "t.hdr");
    EXPECT_EQ(read(kOut / "t.hdr").substr(0, 10), "#?RADIANCE");
    EXPECT_THROW(img.save(kOut / "t.jpg"), std::runtime_error);
}
