# raytracer

A physically based **path tracer** written from scratch in C++17. It renders scenes described in
JSON to PNG or HDR images, using global illumination, soft shadows from area lights, glass and
metal materials, depth of field and smooth-shaded triangle meshes, all on the CPU.

![Cornell box](docs/cornell.png)

| Spot the cow under an evening sky, with depth of field | Every material type |
|:--:|:--:|
| ![spot](docs/spot.png) | ![materials](docs/materials.png) |

The first ray tracer I wrote was my final project in a computer graphics course. This is a
separate project built from the ground up afterwards, to explore physically based rendering
properly.

## Features

- **Unidirectional path tracing**, with next-event estimation (explicit light sampling) at diffuse
  surfaces and Russian roulette path termination. Indirect light, colour bleeding and caustics fall
  out of the simulation; there is no ambient term.
- **Materials**: Lambertian diffuse, metal with adjustable roughness, dielectric glass with Fresnel
  reflection and total internal reflection, and emissive surfaces.
- **Area lights**: any sphere or quad can emit light, which gives soft shadows. A gradient sky
  works as an environment light.
- **Thin-lens camera** with aperture and focus distance, for depth of field.
- **Geometry**: spheres, quads, boxes, and triangle meshes loaded from Wavefront OBJ with automatic
  smooth normals, fitting, rotation and placement.
- **SAH BVH**: one bounding volume hierarchy over *all* primitives, built with a binned surface area
  heuristic and traversed front-to-back without recursion.
- **Multithreaded** tile renderer. Each pixel has its own seeded random stream (PCG32), so a render is
  bit-for-bit identical however many threads are used.
- **Output**: ACES filmic tone mapping to sRGB PNG/PPM, or linear Radiance `.hdr`.
- **JSON scenes** with precise error messages (`cornell.json: objects[3].radius: must be positive`).

## Build and run

You need CMake 3.16+ and a C++17 compiler (GCC 9+, Clang 10+, Xcode 12+ or Visual Studio 2019+).
glm, nlohmann/json and GoogleTest are downloaded on the first configure, unless they are already installed.

```sh
cmake --preset release
cmake --build --preset release
./build/release/raytracer scenes/cornell.json                    # writes cornell.png
```

(Visual Studio puts the program in `build\release\Release\`. Without presets: `cmake -B build && cmake --build build --config Release`.)

```text
raytracer <scene.json> [options]
  -o, --output FILE     .png, .ppm or .hdr (default: <scene name>.png)
  -s, --size WxH        image size
  -n, --samples N       paths per pixel (more = less noise, slower)
  -b, --bounces N       maximum path length
  -e, --exposure X      brightness before tone mapping
      --seed N          random seed
  -j, --threads N       worker threads (default: all cores)
  -q, --quiet           no progress output
```

A quick preview takes about a second: `raytracer scenes/spot.json -s 640x360 -n 16`. The images
above use 512–1024 samples per pixel and take between 20 seconds and a couple of minutes each on a 4-core machine.

## Writing scenes

Scenes are JSON; comments are allowed. A minimal example:

```jsonc
{
  "camera": { "position": [0, 1, 4], "target": [0, 0.5, 0], "fov": 40 },
  "sky": { "zenith": [0.3, 0.5, 0.9], "horizon": [0.9, 0.9, 1.0] },
  "materials": {
    "ground": { "type": "diffuse", "color": 0.5 },
    "gold":   { "type": "metal", "color": [1.0, 0.8, 0.4], "roughness": 0.2 }
  },
  "objects": [
    { "type": "quad", "corner": [-5, 0, -5], "u": [0, 0, 10], "v": [10, 0, 0], "material": "ground" },
    { "type": "sphere", "center": [0, 0.5, 0], "radius": 0.5, "material": "gold" }
  ]
}
```

The full reference is in [`scenes/README.md`](scenes/README.md).

## How it works

| File | What it does |
|------|--------------|
| [`src/rt/renderer.cpp`](src/rt/renderer.cpp) | The path tracing loop, direct light sampling, Russian roulette and the tiled multithreaded renderer |
| [`src/rt/material.cpp`](src/rt/material.cpp) | How each material scatters light: cosine-weighted diffuse, rough reflection, Fresnel-weighted refraction |
| [`src/rt/bvh.h`](src/rt/bvh.h), [`bvh.cpp`](src/rt/bvh.cpp) | Binned SAH construction and stack-based traversal, generic over primitive type |
| [`src/rt/primitives.cpp`](src/rt/primitives.cpp) | Ray intersection for spheres (numerically stable quadratic), quads and triangles (Möller–Trumbore) |
| [`src/rt/camera.cpp`](src/rt/camera.cpp) | Thin-lens camera |
| [`src/rt/mesh.cpp`](src/rt/mesh.cpp) | OBJ parser and vertex-normal generation |
| [`src/rt/scene_loader.cpp`](src/rt/scene_loader.cpp) | JSON scene parsing and validation |
| [`src/rt/image.cpp`](src/rt/image.cpp) | Tone mapping and image output |

Every path starts at the camera. At each surface it hits, a diffuse material asks a random light
directly how much light arrives, and that sample is shadow-tested. The path then continues in a
random direction drawn from the material. Light found by hitting an emitter is counted only when
it could not have been sampled directly, which avoids counting it twice. After a few bounces,
dim paths are randomly terminated, and the survivors are weighted up so the average stays correct.

## Tests

```sh
ctest --preset release
```

The 51 tests include:

- **Furnace tests**: a white diffuse or glass sphere under a uniform white sky must come out
  exactly as bright as the sky. Any energy gain or loss in the integrator fails these.
- **Analytic light test**: direct lighting from a small area light matches the irradiance
  formula within 1%.
- **BVH vs brute force**: thousands of random and axis-aligned rays against a random mix of
  spheres, quads and triangles must give identical closest hits and shadow-ray answers.
- **Unit tests** for every intersection routine, Snell's law, Fresnel and total internal
  reflection, the cosine distribution of diffuse bounces, depth-of-field focus, OBJ parsing,
  scene-file errors and image output.
- **Determinism**: the same image for 1 or 5 threads.
- **End-to-end** runs of the program on every bundled scene.

CI builds and tests on Linux (GCC and Clang), macOS and Windows. It also runs the suite under
AddressSanitizer and UndefinedBehaviorSanitizer.

## Credits

- Spot the cow by [Keenan Crane](https://www.cs.cmu.edu/~kmcrane/Projects/ModelRepository/), released into the public domain.
- [stb_image_write](https://github.com/nothings/stb) (public domain), [glm](https://github.com/g-truc/glm) (MIT),
  [nlohmann/json](https://github.com/nlohmann/json) (MIT), [GoogleTest](https://github.com/google/googletest) (BSD-3).
- The Cornell box is the classic test scene from Cornell University's Program of Computer Graphics.

## License

[MIT](LICENSE). Third-party code keeps its own license (see Credits).
