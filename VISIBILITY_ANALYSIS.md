# Visibility Analysis — Documentation

## What it does

For any scene in `src/main.cc`, instead of rendering an image it reports, for
every object (primitive):

- **total area** — exact analytic surface area of the object
- **visible area** — how much of its surface the camera can see, in world units²
- **projected area** — the visible area projected perpendicular to the view rays
- **lit visible area** — the part of the visible area whose direct illumination
  from the scene's lights is at least a threshold you choose

All analysis output goes to a single Markdown file: each analyze run
(over)writes `visibility_summary.md` in the current directory with a
per-object table plus a "Scene totals" section. Nothing is printed to
stdout in analyze mode. Consolidated totals for the tested scenes are
recorded in `SCENE_STATS.md`. Rendering without the `analyze` argument
is unchanged (PPM on stdout, as before).

## How to use

```sh
cmake -S . -B build && cmake --build build -j4

./build/raytrace <scene> analyze [threshold]   # writes ./visibility_summary.md
```

**Run from the repository root** (the directory containing `CMakeLists.txt`).
Scenes 12–14 load `./gltf2s/...` by relative path and fail from other
directories; scene 3/9 find `earthmap.jpg` via the `images/` search.

- `<scene>` — same numbers as normal rendering (1–14, default 11).
- `analyze` — required to switch from rendering to analysis.
- `[threshold]` — optional direct-illumination threshold (default `1.0`).
  A visible patch counts as lit when its illumination luminance is ≥ threshold.
  The emitted colors in this project are arbitrary units (e.g. Cornell light
  emits 15), so pick the threshold per scene. Larger threshold ⇒ smaller lit area.

Examples:

```sh
./build/raytrace 7 analyze 1.0        # Cornell box, threshold 1.0
./build/raytrace 12 analyze           # glTF test scene (default threshold)
./build/raytrace 5 analyze 0            # threshold 0: everything visible counts as lit
```

Camera settings come from the scene itself (resolution, samples per pixel,
position). For analysis two overrides apply: defocus blur is disabled
(point camera) and ray time is fixed at 0, so moving spheres are measured
at one instant. Use a perfect-square samples-per-pixel (100, 400, …)
for predictable cost — effective samples are `floor(sqrt(spp))²`.

Output (`visibility_summary.md`) is one Markdown table with columns
`object_id, total_area, visible_area, projected_area, lit_visible_area,
hits, front_frac, clamped_frac, min_depth, max_depth, mean_depth`,
followed by a "Scene totals" list summing all objects (depth range spans
all hits).

- `object_id` — assigned per primitive when added to a `hittable_list`
  (or during collection). One row per primitive; a `box()` yields 6 rows.
- `front_frac` — fraction of hits on the geometric front face (useful since
  `quad`/`tri` are double-sided and many scene quads face away from the camera).
- `clamped_frac` — fraction of hits where the slant correction hit its floor
  (see below); high values mean the surface-area number is less reliable.
- Scene totals are printed once, in the "Scene totals" list at the end of
  the file — the table itself contains no totals row, so summing a column
  by hand gives exactly the printed total.

## How it works

### 1. Total area (exact, no rays)

Each primitive computes its own area when created/queried:

- `sphere`: $4\pi r^2$
- `quad`: $|u \times v|$ (parallelogram)
- `tri`: $\tfrac12 |(b-a)\times(c-a)|$

Wrappers (`translate`, `rotate_y`, `constant_medium`, `hittable_list`,
`bvh_node`) forward to their children. `bvh_node` with a single-object span
(`left == right`) counts it once.

### 2. Visible area (camera rays only)

For every pixel and stratified sub-sample, cast the primary ray exactly as
rendering does, but stop at the first hit (no bouncing, no shading, no lights
in the path). The camera is a viewpoint, not a light source: a shadowed
surface is still visible.

Each ray owns one equal slice of its pixel's patch (samples divide the pixel,
so overlapping/duplicate coverage cannot double-count). The slice's solid
angle $\Delta\Omega$ is computed once per pixel from the camera geometry
(pixel area on the viewport × off-axis cosine ÷ distance², ÷ samples).

Patch sizes along the ray:

```
projected patch = distance² × ΔΩ
surface patch   = projected patch ÷ max(|cos θ|, 0.01)
```

- `distance²` — the ray cone spreads with distance.
- `cos θ` — angle between ray and surface normal at the hit
  (`rec.normal`): 1 = straight-on, small = grazing. A slanted surface is
  stretched inside the same cone, hence the division. The 0.01 floor prevents
  infinite patches at silhouette edges; affected hits are counted in
  `clamped_frac`.

Summing surface patches per object ID gives its visible area. Identities:

- Opaque objects: only the closest hit per ray counts (occlusion handled).
- A fully visible quad measures its full area regardless of slant.

### 3. Lit visible area (direct light only)

At each camera hit, estimate direct illumination $E$ at that point (in
`src/analysis/visibility.h`):

1. Lights are collected from primitives whose material is `diffuse_light`.
   **Quad and triangle lights are supported** (sampled on their surface);
   sphere lights are skipped. Textured lights use one representative color
   sampled at $(0,0)$ — exact for solid-color lights, which is what all
   scenes here use.
2. For each light, sample points on its surface (stratified grid).
3. From the hit point, cast a shadow ray to each sample. Blocked ⇒ no
   contribution. The side measured is the side facing the camera
   (`rec.normal`, already flipped by `set_face_normal`), which matters
   because many scene quads are back-facing to the camera.
4. Contribution: $L_e \cos_{\text{surface}} \cos_{\text{light}} A_{\text{light}} / d^2$,
   averaged over samples. Emission is treated as front-sided
   ($\cos_{\text{light}} \le 0$ contributes 0), even though the renderer's
   `diffuse_light::emitted()` is double-sided.
5. If luminance($E$) ≥ threshold, the patch counts as lit.

**Direct light only:** illumination arriving via bounces off other surfaces
(which the path tracer does render) is not counted. E.g. the Cornell box
ceiling correctly reports lit area 0 — it is behind the light's emitting
side and in reality is lit only by bounce.

`lit_visible_area / total_area` is *not* "fraction of the object that is
lit" — it is the lit fraction of the camera-visible part. Whole-object lit
fraction would need sampling points over the entire surface, including
parts the camera cannot see.

## Calling it from C++ on a scene

```cpp
#include "analysis/visibility.h"

hittable_list world;   // ... build scene as usual ...
camera cam;            // ... set fields as usual ...

// Usually done inside render_or_analyze in main.cc:
auto prims  = collect_primitives(world);                       // leaf primitives, ids assigned
auto lights = collect_area_lights(prims);                      // quad/tri diffuse_light primitives
auto stats  = cam.analyze_visible_area(world, prims, lights, /*threshold=*/1.0);
std::ofstream md("visibility_summary.md");
print_visibility_summary_md(md, stats);
```

`collect_primitives` flattens `hittable_list`, `bvh_node`, `translate`,
`rotate_y`, `constant_medium`, and nested lists (e.g. `box()`), deduplicated
by pointer. The given world must be a `hittable_list` (all scenes are);
a bare primitive passed by reference cannot be turned into a `shared_ptr`.

In `main.cc` the wiring is: optional `argv[2] == "analyze"` (optional
`argv[3]` = threshold) sets a flag; every scene's render call goes through
`render_or_analyze(cam, world[, threads])`, which analyzes instead of
rendering when the flag is on. Any other second argument prints usage and
exits with code 1.

## Tests and measured proof

Unit tests: `tests/visibility_test.cc` (no framework; plain checks).

```sh
g++ -std=c++17 -I src tests/visibility_test.cc src/external/tiny_gltf/tiny_gltf_v3.c -o /tmp/opencode/visibility_test
/tmp/opencode/visibility_test
```

Covered with known-answer checks:

- analytic total areas (sphere/quad/tri/box = 22 for a 1×2×3 box)
- sphere visible area vs the exact finite-distance cap
  $2\pi R^2(1 - R/D)$ (note: from a nearby camera the visible cap is *less*
  than a hemisphere), at two resolutions, and BVH-wrapped
- far-sphere projected area → $\pi R^2$
- facing quad and grazing quad visible area = total area, finite
- occlusion (rear sphere ≈ 0), object behind camera = 0, empty world
- illumination: $E$ at a point under a quad light vs the closed-form value,
  occluder blocking, huge threshold ⇒ 0, flipped-normal (back-facing) floor lit
- `constant_medium` unwraps to its boundary once

Scene-level spot checks (measured):

- Scene 5 (`quads`): all five quads report total 16.000000, visible ≈ 16.000
  (fully in frame), projected smaller where slanted, lit 0 (scene has no lights).
- Normal rendering regression: scene 5 PPM hash is byte-identical before and
  after this change (`md5 ef51d87a8d99337c630fb2fd572e9785` both runs).
- Independent cross-checks (Python, not using this code's formulas):
  projected area matches a numerically integrated exact value to 0.00% for
  spheres at three distances; visible surface area is within −0.6% of the
  exact cap formula (small systematic underestimate from grazing-edge clamping);
  direct illumination at a test point matches a numerical area-light integral
  within +0.14%; scene 12's triangle area computed straight from the glTF
  vertices is 0.500000 vs program-visible 0.500005.

## Limitations / edge cases

- Scenes 8/9/10 (`constant_medium` volumes): the boundary primitive is
  collected once, but volume scattering hits have no real surface; treat
  results for those objects with care. Scene 9 is also too expensive to analyze.
- Scene 14 references a glTF file that is not in the repo (throws) — unrelated
  to analysis.
- glTF scenes: per-triangle rows (mesh grouping is lost by the reader);
  emissive triangle lights are supported, textured emission is approximated
  by its $(0,0)$ sample.
- Coplanar overlapping primitives (e.g. scene 11's pyramid base triangles on
  the floor plane) are shadowed by whichever was added first — by design of
  closest-hit ties.
- Analysis is single-threaded; large scenes at high spp are slower than the
  multithreaded render. Scene 13 (CesiumMilkTruck, linear triangle list)
  is particularly slow.
- Results are estimates: error decreases with resolution/samples (stratified
  sampling makes it converge steadily, not randomly).
