# AGENTS.md

C++17 ray tracer (RTIOW-style, header-only) + glTF import. No tests, lint, CI, or package manager.

## Build / run

```sh
cmake -S . -B build && cmake --build build -j4
./build/raytrace 12 > out.ppm   # run from repo root
```

- Single target `raytrace` = `src/main.cc` + `src/external/tiny_gltf/tiny_gltf_v3.c`; `src/` is the private include dir (`CMakeLists.txt`). `build/` is gitignored.
- Output is PPM (`P3`) to **stdout**; progress/diagnostics go to stderr — redirect stdout only for the image. Visual inspection needs an external PPM viewer/converter.
- Scene is chosen by argv integer (no args = 11): 1 bouncing spheres, 2 checkered spheres, 3 earth, 4 perlin, 5 quads, 6 simple light, 7 cornell box, 8 cornell smoke, 9 book2 final, 10 cornell smoke multithreaded, 11 triangle pyramid, 12–14 glTF. Out-of-range values silently do nothing (exit 0).
- Avoid 8 (`samples_per_pixel=5000`) and 9 (`800px × 10000 spp`) for verification — hours. For a quick smoke test prefer 11 (default, 600×600×10spp) or 12.

## Layout

- `src/main.cc` — all scene definitions + `main` dispatch. New scenes go here; there is no config/CLI beyond the integer.
- `src/core/` — `vec3/ray/interval/hittable{,_list}/camera/rtweekend` (globals `pi`, `infinity`, `random_double`, `make_shared` usings) and `rtw_stb_image.h`.
- `src/appearance/` — `color`, `material` (lambertian/metal/dielectric/diffuse_light/isotropic), `texture`, `perlin`, `constant_medium`.
- `src/shape/` — `sphere`, `quad` (+`box`/`translate`/`rotate_y` wrappers), `tri`.
- `src/optimize/` — `aabb`, `bvh_node`.
- `src/reader/gltf2.h` — glTF → `hittable_list` of `tri`s + camera import (see limits below).
- `src/external/` — vendored `stb_image.h` and `tiny_gltf/`; do not edit.
- `portablePixMaps/*.ppm` — committed reference renders, not build output. `images/earthmap.jpg` is the only texture asset; `gltf2s/` holds the two usable models.

## Gotchas

- **Run from repo root.** glTF paths are hard-coded `./gltf2s/...` in `main.cc`; running from `build/` breaks cases 12–14. `earthmap.jpg` is found via `images/` search in `rtw_stb_image.h` (override with `RTW_IMAGES` env var), so cases 3/9 tolerate other cwds.
- **Case 14 is broken**: it opens `./gltf2s/dining-room-light-ver_camera_with.glb`, which is not in the repo (throws). Don't use it as a test.
- **Stratified sampling truncates spp**: `camera::initialize()` uses `floor(sqrt(samples_per_pixel))²` effective samples. Non-square values (10, 200, 5000) render slightly fewer samples than set; pick perfect squares (100, 400…) for predictable cost/brightness.
- **Include order is fragile**: headers are mostly header-only with circular-ish includes (e.g. `camera.h` includes `appearance/material.h` relatively and `shape/tri.h` at the bottom for `add_light_behind_cam`; `reader/gltf2.h` includes `core/camera.h`). Mirror `main.cc`'s include order and use `inline` for free functions in headers.
- **Two render paths**: `cam.render(world)` streams rows to stdout single-threaded; `cam.render(world, N)` buffers `pixels` and splits scanlines across `N` threads (`renderByParts`). Progress counters are unsynchronized shared state — noisy, not a bug to chase.
- **RNG is unseeded `std::rand()`** (`rtweekend.h`): renders are repeatable run-to-run, and multithreaded runs share global rand state.
- **glTF reader limits** (`reader/gltf2.h`): triangle-list primitives only; `POSITION` must be float VEC3. Node transforms are baked into vertices. PBR mapping is a deliberate approximation: any emissive → `diffuse_light`, `metallic ≥ 0.5` → `metal` (roughness as fuzz), else `lambertian`; no textures/normals/transmission. Default material (index −1) → rough white metal.
- No `srand`, no error handling around scene selection; `gltf2_open` throws `std::runtime_error` on parse failure.
