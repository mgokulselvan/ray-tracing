# Visibility Analysis Plan — Visible Surface Area

## Goal

For a given scene and camera, compute how much of each object's surface is
actually visible from the camera, measured in world units².

"Visible" means:

- the surface point is inside the camera frustum, and
- the straight line from the camera to that point is not blocked by another
  object (no occlusion).

Example: in the Cornell box, a box in front of the back wall hides part of
that wall — the hidden part does not count. The far side of a sphere also
does not count, because the sphere itself blocks the camera's view.

This is **not** pixel count and **not** the object's total surface area.

## Quantity being computed

For object $i$ and a point camera at $C$:

$$
A_{\text{vis}}(i)=\int_{S_i} V(x,C)\,[x \text{ in frustum}]\,dx
$$

where $V(x,C)=1$ iff segment $C \to x$ is unoccluded.

Two numbers will be reported per object:

- **Visible surface area** — true 3D area of the visible surface:
  $A_{\text{surf}} = \dfrac{d^2\,\Delta\Omega}{\cos\theta}$
- **Visible projected area** — silhouette area perpendicular to the view
  direction: $A_{\text{proj}} = d^2\,\Delta\Omega$

where:

- $d$ = distance from camera to hit point
- $\Delta\Omega$ = solid angle of one stratified sub-sample
- $\theta$ = angle between the view ray and the surface normal at the hit

Projected area is numerically stable. True surface area grows large at
grazing angles ($\cos\theta \to 0$), so $\cos\theta$ will be clamped at a
floor (e.g. 0.01) and the fraction of clamped hits reported.

## Decisions (defaults)

| Decision | Default |
|---|---|
| Camera model | Point camera at `lookfrom`, `defocus_angle = 0` |
| Time for moving spheres | Fixed snapshot, $t = 0$ |
| Back faces (`tri`/`quad` are double-sided) | Count what the renderer shows, tally front/back separately |
| Granularity | Per-primitive (per-triangle for glTF) |

## Approach: pixel-accumulation

Reuse the primary rays the camera already casts. `world.hit()` already
returns only the closest surface, so occlusion handling is free — no new
ray types needed. One ray per sample, no bounce recursion, so this is much
cheaper than a full render at the same resolution.

### Step 1 — Tag objects with IDs (plumbing)

`hit_record` currently knows *where* a ray hit, but not *which object*.

- `src/core/hittable.h`: add `int id` to `hittable` (default −1) and
  `int object_id` to `hit_record`.
- `src/shape/sphere.h`, `src/shape/quad.h`, `src/shape/tri.h`: set
  `rec.object_id = id` in each `hit()`.
- `src/core/hittable_list.h`: `add()` auto-assigns a unique id if unset.
  Use a shared/global counter (not per-list) because `box()` builds a nested
  `hittable_list` of 6 quads. Safe because `main` runs exactly one scene per
  process.
- `translate` / `rotate_y` / `bvh_node` already pass `hit_record` through,
  so ids survive BVH wrapping. (Relevant for the CesiumMilkTruck glTF scene,
  which otherwise does a linear scan over all triangles.)

### Step 2 — Analysis pass in `camera`

Add `camera::analyze_visible_area(world, opts)` (in `src/core/camera.h`, to
reach private members `pixel00_loc`, `pixel_delta_u/v`, `get_ray`).

- Small refactor of `get_ray()`: optional fixed-time parameter, and bypass
  defocus-disk sampling during analysis.
- Precompute per-pixel solid angle in `initialize()`:
  $\Delta\Omega_{\text{pixel}} \approx
  \dfrac{|pixel\_delta\_u \times pixel\_delta\_v|\,\cos(\text{off-axis})}{r^2}$,
  then $\Delta\Omega_{\text{sub}} = \Delta\Omega_{\text{pixel}} / spp_{\text{eff}}$.
- For each pixel and each stratified sub-sample
  ($spp_{\text{eff}} = \lfloor\sqrt{spp}\rfloor^2$ — use perfect squares such
  as 100 or 400):
  - cast the primary ray,
  - on hit, compute $d = |rec.p - C|$ (Euclidean, not `rec.t`, since ray
    directions are not unit length) and
    $\cos\theta = |\text{dot}(-\text{unit\_dir}, rec.normal)|$,
  - accumulate $d^2\Delta\Omega$ (projected) and
    $d^2\Delta\Omega / \max(\cos\theta, \text{floor})$ (surface) into that
    object's bucket.
- Per-object stats returned: visible surface area, visible projected area,
  hit count, min/max/mean depth, mean $\cos\theta$, front/back split,
  clamped-hit fraction.

### Step 3 — CLI wiring and output

- `main` already takes the scene number as `argv[1]`. Add optional
  `argv[2] == "analyze"`: set a `cam.analyze` flag before the existing
  `cam.render(...)` calls (a small shim at the call sites in
  `src/main.cc`). Normal rendering is unchanged.
- Analysis prints CSV to stdout (progress still to stderr):

```csv
object_id,hits,visible_surface_area,visible_projected_area,mean_depth,front_frac,clamped_frac
```

Usage:

```sh
cmake -S . -B build && cmake --build build -j4
./build/raytrace 12 analyze > visible_area.csv
```

## Validation

1. **Single sphere**, radius $R$, fully in frame, unoccluded:
   visible surface area $= 2\pi R^2$ (front hemisphere),
   projected area $= \pi R^2$.
2. **Single quad** facing the camera, fully in frame:
   surface area $= |u \times v|$; projected $=$ that $\times \cos(\text{incidence})$.
3. **Occlusion test**: two aligned spheres → rear sphere's visible area ≈ 0
   (small halo only).
4. **Convergence**: 400px/100spp vs 800px/400spp should agree within ~1–2%.
   Larger disagreement means thin/small triangles are under-resolved.

Out of scope for v1: scenes 8/9/10 (`constant_medium` volumes — boundary is
shared with a volume wrapper) and scene 14 (broken: missing glTF model).

## Phase 2 (only if pixel accuracy is insufficient)

Per-primitive surface sampling, independent of image resolution:

- Triangle: uniform barycentric samples, total area
  $\tfrac12|(b-a)\times(c-a)|$.
- Quad: uniform $(\alpha,\beta)\in[0,1]^2$, total area $|u\times v|$.
- Sphere: uniform directions, total area $4\pi R^2$.
- Cast a ray from each sample point to the camera; visible iff the first hit
  is the sample point itself (small tolerance gap).
  $A_{\text{vis}} = A_{\text{total}} \times \text{visible fraction}$.

Costs more plumbing: enumerating primitives requires flattening
`bvh_node` / `translate` / `rotate_y` / `hittable_list` (children are
private), plus a sampler per shape. Use it to cross-check glTF results
from the pixel method.

## Files touched (phase 1)

| File | Change |
|---|---|
| `src/core/hittable.h` | `id` on `hittable`, `object_id` on `hit_record` |
| `src/shape/sphere.h`, `quad.h`, `tri.h` | Propagate id into `hit_record` |
| `src/core/hittable_list.h` | Auto-assign ids in `add()` |
| `src/core/camera.h` | `analyze_visible_area()`, `get_ray` fixed-time/defocus bypass |
| `src/main.cc` | Optional `analyze` argv flag |

No changes to `src/external/`, the glTF reader, or materials.

## Implementation status

Implemented (see `VISIBILITY_ANALYSIS.md` for usage):

- IDs + `surface_area()` on primitives/wrappers; stats keyed by object ID.
- `camera::analyze_visible_area()` — visible + projected area per primitive.
- Direct-illumination threshold (`lit_visible_area`) via quad/tri area lights
  sampled in `src/analysis/visibility.h`; back-facing surfaces use the
  camera-facing normal (`rec.normal`).
- Call any scene with `./build/raytrace <scene> analyze [threshold]`.
- Tests in `tests/visibility_test.cc` (32 checks, known-answer values).
