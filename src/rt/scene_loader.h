#pragma once

#include "rt/scene.h"

#include <filesystem>
#include <stdexcept>
#include <string>

namespace rt {

class SceneError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Loads a JSON scene (see scenes/README.md). Model paths are relative to the scene file.
// Errors name the file and the JSON location, e.g. "box.json: objects[2].radius: must be positive".
Scene loadScene(const std::filesystem::path& path);
Scene parseScene(const std::string& json, const std::filesystem::path& baseDir, const std::string& sourceName = "<scene>");

}  // namespace rt
