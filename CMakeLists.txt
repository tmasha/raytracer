cmake_minimum_required(VERSION 3.16)
project(raytracer VERSION 1.0.0 DESCRIPTION "A physically based path tracer" LANGUAGES CXX)

option(RT_BUILD_TESTS "Build the tests (downloads GoogleTest)" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
include(FetchContent)
find_package(Threads REQUIRED)

# Dependencies: use installed packages when available, otherwise download them.
find_package(glm CONFIG QUIET)
if(NOT TARGET glm::glm)
  FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 0af55ccecd98d4e5a8d1fad7de25ba429d60e863) # 1.0.1
  set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
  set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(glm)
endif()

find_package(nlohmann_json 3.10 CONFIG QUIET)
if(NOT TARGET nlohmann_json::nlohmann_json)
  FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
  FetchContent_MakeAvailable(json)
endif()

add_library(rt_warnings INTERFACE)
if(MSVC)
  target_compile_options(rt_warnings INTERFACE /W4 /permissive-)
else()
  target_compile_options(rt_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow)
endif()

add_library(rt_stb STATIC src/rt/stb_impl.cpp)
target_include_directories(rt_stb SYSTEM PUBLIC third_party)
if(MSVC)
  target_compile_definitions(rt_stb PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_library(rt_core STATIC
  src/rt/bvh.cpp
  src/rt/camera.cpp
  src/rt/image.cpp
  src/rt/material.cpp
  src/rt/mesh.cpp
  src/rt/primitives.cpp
  src/rt/renderer.cpp
  src/rt/scene.cpp
  src/rt/scene_loader.cpp)
target_include_directories(rt_core PUBLIC src)
target_link_libraries(rt_core
  PUBLIC glm::glm Threads::Threads
  PRIVATE nlohmann_json::nlohmann_json rt_stb rt_warnings)
target_compile_definitions(rt_core PUBLIC GLM_FORCE_SILENT_WARNINGS)

add_executable(raytracer apps/main.cpp)
target_link_libraries(raytracer PRIVATE rt_core rt_warnings)
target_compile_definitions(raytracer PRIVATE RT_VERSION="${PROJECT_VERSION}")

if(RT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
