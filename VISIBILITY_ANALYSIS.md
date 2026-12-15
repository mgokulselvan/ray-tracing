# Visibility Analysis — Documentation

Full math derivation and step-by-step algorithm: see
`VISIBILITY_MATH_AND_ALGORITHM.md`. This file is the usage reference.

## What it does

For any scene, analysis runs **together with rendering** (one pass produces
both the PPM image and the statistics) and reports, for every object
(primitive):

- **total area** — exact analytic surface area of the object
- **visible area** — how much of its surface the camera can see, in world units²
- **projected area** — the visible area projected perpendicular to the view rays
- **lit visible area** — the part of the visible area whose per-sample
  outgoing-radiance estimate (the renderer's own estimate, bounces included)
  reaches a threshold you choose

All analysis output goes to a single Markdown file. Nothing is printed to
stdout in analyze mode. Consolidated totals for tested scenes are recorded
in `SCENE_STATS.md`. Rendering without `--analyze` is unchanged.

## How to use

```sh
cmake -S . -B build && cmake --build build -j4

# analyze sample scene 7 (Cornell box) with threshold 1.0:
./build/raytrace --sample 7 --analyze 1.0
# -> writes ./visibility_summary.md and ./out.ppm
```

**Run from the repository root.** glTF files are loaded by the path you pass
(`--gltf2 <path>`), and the earth texture is found via the `images/` search.

Options (see `--help`):

- `--sample <1..10>` — built-in scene (1 bouncing spheres, 2 checkered
  spheres, 3 earth, 4 perlin spheres, 5 quads, 6 simple light, 7 Cornell box,
  8 Cornell smoke, 9 book2 final, 10 Cornell smoke multithreaded)
- `--analyze <threshold>` — **required value**; enables analysis and sets the
  lit threshold on the per-sample radiance channel sum
  ($L_x+L_y+L_z \ge \tau$). Larger threshold ⇒ smaller lit area.
- `--analysis-out <file.md>` — analysis output path (default
  `./visibility_summary.md`)
- `--render-out <file.ppm>` — render output path (default `./out.ppm`);
  analysis mode still renders the image alongside the statistics
- `--gltf2 <file>` / `--gltf2cam` — load a glTF/GLB scene (optionally its camera)
- `--flashon` — add an emissive triangle behind the camera
- `--threads <n>` — worker threads for rendering/analysis (default 1)
- `--cam spp|width|ar|bounces|lookfrom|lookat|defocus|vfov|vup|background|example ...`
  — camera overrides, e.g. `--cam width 100 spp 100`

Examples:

```sh
./build/raytrace --sample 5 --analyze 1.0                      # quads (no lights)
./build/raytrace --sample 7 --analyze 0.5 --threads 4          # Cornell, faster, lower threshold
./build/raytrace --gltf2 gltf2s/testone.gltf --analyze 1.0     # glTF model
./build/raytrace --sample 3 --cam width 200 spp 100 --analyze 1.0
```

Camera settings come from the scene/overrides. In analyze mode the defocus
disk is disabled (point camera) and primary-ray time is fixed at 0 (moving
spheres measured at one instant); the original defocus setting is restored
afterwards. Use a perfect-square spp (100, 400, …) for predictable cost —
effective samples are `floor(sqrt(spp))²`.

Output (`visibility_summary.md`) is one Markdown table with columns
`object_id, total_area, visible_area, projected_area, lit_visible_area,
hits, front_frac, clamped_frac, min_depth, max_depth, mean_depth`,
followed by a "Scene totals" list summing all objects.

- `object_id` — assigned per primitive when added to a `hittable_list`
  (or during collection). One row per primitive; a `box()` yields 6 rows.
- `front_frac` — fraction of hits on the geometric front face (useful since
  `quad`/`tri` are double-sided and many scene quads face away from the camera).
- `clamped_frac` — fraction of hits where the slant correction hit its floor
  (see math doc); high values mean the surface-area number is less reliable.

## How it works (summary)

Exact total areas: sphere $4\pi r^2$, quad $|u\times v|$,
tri $\tfrac12|(b-a)\times(c-a)|$; wrappers forward to children.

Visible/projected area: each stratified primary sample owns an equal share
$\omega_{\text{sub}}$ of its pixel's solid angle. A hit at distance $d$ with
slant $\cos\theta$ to the normal contributes
$\Delta A_{\text{proj}} = d^{2}\omega_{\text{sub}}$ and
$\Delta A_{\text{surf}} = \Delta A_{\text{proj}}/\max(\cos\theta,0.01)$.
Summing per object gives the reported areas; closest-hit gives occlusion.

Lit area: at the primary hit, the renderer's importance-sampled outgoing
radiance estimate $\hat L_o$ is computed (light sampling via the registered
`world.lights`, mixed 50/50 with the material pdf). If
$\hat L_{o,x}+\hat L_{o,y}+\hat L_{o,z} \ge \tau$, the patch counts as lit.
Emissive and specular (`skip_pdf`) hits return before this test, so their
lit area stays 0. Full equations: `VISIBILITY_MATH_AND_ALGORITHM.md`.

## Calling it from C++

```cpp
#include "analysis/visibility.h"

hittable_list world;   // ... build scene as usual ...
camera cam;            // ... set fields as usual ...
hittable_list render_world(make_shared<bvh_node>(world));
render_world.lights = world.lights;

auto prims = collect_primitives(world);   // leaf primitives, ids assigned
auto stats = cam.render_and_analyze(render_world, /*threads=*/4, prims,
                                    /*threshold=*/1.0, /*render_out=*/"out.ppm");
std::ofstream md("visibility_summary.md");
print_visibility_summary_md(md, stats);
```

`collect_primitives` flattens `hittable_list`, `bvh_node`, `translate`,
`rotate_y`, `constant_medium`, and nested lists (e.g. `box()`), deduplicated
by pointer. The given world must be a `hittable_list` (all scenes are);
a bare primitive passed by reference cannot be turned into a `shared_ptr`.

In `main.cc` the wiring is: `--analyze <τ>` sets a flag; after scene
construction the BVH `render_world` is built, and either
`cam.render_and_analyze(...)` (analyze + render in one pass, then the
Markdown summary is written) or `cam.render(...)` is called.

## Verification (measured)

There is no test suite in the repo currently. Fixes in the follow-up commit
were verified by direct runs:

- Sphere/quad ID probe: sphere hit now reports its own `object_id`
  (was −1 before the fix); quad unchanged.
- No-light analyze (`--sample 2 --analyze 1.0`, previously aborted exit 134):
  now exits 0 and writes correct sphere rows
  (`total_area=1256.637` $=4\pi\cdot10^{2}$ per sphere).
- Rendering regression: scene 6 PPM hash identical before/after
  (`md5 74e2d7bb1c4ce37ae9f796bad909a9d0`, `--cam width 120 spp 25 --threads 1`).
- Threaded vs single-thread analysis (scene 5, width 100, spp 100):
  totals agree within sampling noise (visible 79.998 @1 thread vs
  80.009 @4 threads; both total 80.000).
- Earlier independent cross-checks of the geometric estimator (Python
  numeric integration, separate from this code): projected area matched to
  0.00% for spheres at three distances; visible surface area within −0.6%
  of the exact finite-distance cap $2\pi R^{2}(1-R/D)$.

## Limitations / edge cases

- The lit threshold applies to a **single-sample** radiance estimate, so at
  low spp the lit area is noisy; it also includes albedo and bounce light.
  Emissive and specular primary hits never count as lit.
- Scenes with `constant_medium` volumes: the boundary primitive is collected
  once, but volume scattering hits have no real surface; treat results for
  those objects with care. Scene 9 is also very expensive to analyze.
- glTF scenes: per-triangle rows (mesh grouping is lost by the reader).
  Emissive triangles are registered as lights via `is_emissive()`.
- Coplanar overlapping primitives are shadowed by whichever was added first
  (closest-hit ties).
- Results are estimates: the grazing clamp ($\cos\theta$ floor 0.01) biases
  surface area slightly low; error otherwise decreases with
  resolution/samples.
