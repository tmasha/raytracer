FetchContent_Declare(googletest
  URL https://github.com/google/googletest/releases/download/v1.15.2/googletest-1.15.2.tar.gz
  URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(rt_tests
  test_primitives.cpp
  test_bvh.cpp
  test_mesh.cpp
  test_material.cpp
  test_camera.cpp
  test_scene_loader.cpp
  test_renderer.cpp
  test_image.cpp)
target_link_libraries(rt_tests PRIVATE rt_core rt_warnings GTest::gtest_main)
target_compile_definitions(rt_tests PRIVATE
  RT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
  RT_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}")

include(GoogleTest)
gtest_discover_tests(rt_tests DISCOVERY_TIMEOUT 60)

# End to end: the command-line program renders every bundled scene (small and fast).
foreach(scene cornell spot materials)
  add_test(NAME cli.${scene}
    COMMAND raytracer ${PROJECT_SOURCE_DIR}/scenes/${scene}.json -s 96x54 -n 2 -q
            -o ${CMAKE_CURRENT_BINARY_DIR}/cli_${scene}.png)
endforeach()
add_test(NAME cli.hdr_output
  COMMAND raytracer ${PROJECT_SOURCE_DIR}/scenes/cornell.json -s 32x32 -n 1 -q -o ${CMAKE_CURRENT_BINARY_DIR}/cli.hdr)
add_test(NAME cli.help COMMAND raytracer --help)
add_test(NAME cli.missing_scene_fails COMMAND raytracer no-such-scene.json -q)
add_test(NAME cli.bad_option_fails COMMAND raytracer ${PROJECT_SOURCE_DIR}/scenes/cornell.json --samples zero)
set_tests_properties(cli.missing_scene_fails cli.bad_option_fails PROPERTIES WILL_FAIL TRUE)
