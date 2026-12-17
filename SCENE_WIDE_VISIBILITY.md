# Scene-Wide Visibility Analysis

## What it does

A scene-wide visibility analysis that is **independent of the camera point of
view**. Instead of casting rays from the camera through pixels, it probes each
primitive (triangle / quad / sphere) directly: it samples points on the
primitive and shoots rays from both sides of the surface to see what is
visible from the scene in general.

This is a separate module. It does not change the existing camera-based
analysis (`render_and_analyze` / `--analyze`).

## Intuition

The camera-based analysis answers: "what can this camera see?".
The scene-wide analysis answers: "how much of this primitive is exposed to the
rest of the scene, from either side?"

For each primitive we take its center, step a little distance out along the
surface normal on both sides, and from each side send rays toward stratified
sample points spread over the primitive. A sample is considered visible when
the ray hits a surface, bounces around (scatters / samples lights), and
eventually reaches a light source. If no light source is reached, it is not
counted as lit. The emitted color is ignored; only the visibility statistics
are kept.

## How it works (algorithm)

For each leaf primitive `P` (collected with the existing `collect_primitives`):

1. **Center and normal**
   - `tri`: center `c = (a + b + c) / 3`, normal `n = face_normal()`.
   - `quad`: center `c = Q + (u + v) / 2`, normal `n = face_normal()`.
   - `sphere`: center = bounding-box center (sphere center for a stationary
     sphere); normal = the normal at a random point on the sphere
     (`random_unit_vector()`).

2. **Two side origins** (both sides of the surface, offset by one unit)
   - `O+ = c + n * 1`
   - `O- = c - n * 1`

3. **Stratified sample points** over the primitive's hittable region.
   The same stratified convention is used for all primitives (random offsets in a
   unit square, `sqrt(spp) x sqrt(spp)` grid, same as the camera's stratified
   pixel sampling), mapped to each primitive's parameter domain:
   - `tri`: barycentric `p = a + u*(b-a) + v*(c-a)`, `u,v in [0,1]`, folded so
     `u+v <= 1`.
   - `quad`: `p = Q + alpha*u + beta*v`, `alpha,beta in [0,1]`.
   - `sphere`: stratified over the sphere surface (uniform direction via
     stratified `(u,v)`).

   The sample count is `n_samples = floor(sqrt(samples_per_pixel))^2` (the same
   number used for camera pixel samples).

4. **Per (side, sample point `p`)**
   - Build the ray from the side origin toward the sample point:
     `r = ray(O_side, p - O_side)`, `time = 0`.
   - Find the first hit `X` with the existing world hit test
     (`world.hit(r, interval(0.001, infinity), rec)`). Occlusion is handled by
     closest-hit (same as the renderer).
   - Compute the solid angle for the hit point from the ray (used as
     `omega_sub`), with distance measured from the side origin:
     - `d = |X - O_side|`
     - `cos_theta = |dot(-unit(r.dir), unit(rec.normal))|`
     - `dA_cell = total_area(P) / n_samples` (area of one stratified cell)
     - `omega_sub = cos_theta * dA_cell / d^2`
   - Accumulate stats for the hit primitive (same formulas as
     `render_and_analyze` / `ray_color_with_analyze`):
     - `ΔA_proj = d^2 * omega_sub = cos_theta * dA_cell`
     - `ΔA_surf = ΔA_proj / max(cos_theta, cos_floor)`, `cos_floor = 0.01`
     - update `visible_area`, `projected_area`, `hits`, front/back/clamped
       counters, and depth stats (`d`, min/max/mean) on `stats[rec.object_id]`.
   - Determine visibility (lit): run the same shading/bounce logic as
     `ray_color_with_analyze` — the ray scatters/bounces and samples lights with
     the same material/pdf mixing. If the resulting outgoing radiance estimate
     has channel sum `L.x + L.y + L.z >= illumination_threshold`, the sample is
     counted as lit (`lit_visible_area += ΔA_surf`). The emitted color itself is
     ignored.

Only the primary hit's patch is recorded into the stats (bounces use the plain
shading path, same as the existing analyze path).

## Math

- Side origins: `O± = c ± n * δ`, with `δ = 1`.
- Ray: `r(t) = O_side + t * (p - O_side)`.
- Distance (camera-independent): `d = |X - O_side|`.
- Slant: `cos_theta = |(-d_hat) · n_hit|`, `d_hat = unit(p - O_side)`.
- Per-sample cell area (uniform stratification): `dA_cell = A_total(P) / n_samples`.
- Solid angle of the cell seen from the side origin (for the hit):
  `omega_sub = cos_theta * dA_cell / d^2` (so `d^2 * omega_sub = cos_theta * dA_cell`).
- Projected / surface contribution (same as the camera estimator):
  `ΔA_proj = d^2 * omega_sub`, `ΔA_surf = ΔA_proj / max(cos_theta, 0.01)`.
  With the formula above this reduces to `ΔA_proj = cos_theta * dA_cell` and
  `ΔA_surf ≈ dA_cell` for non-grazing hits (a stratified cell contributes its
  own area).
- Lit test (same as existing): lit iff `Lx + Ly + Lz >= illumination_threshold`.

## Implementation

New file: `src/analysis/scene_wide.h` (header-only). No existing file is
modified.

Functions (namespace `scene_wide`):

- `primitive_center(const hittable&)` — center per primitive type.
- `primitive_normal(const hittable&)` — normal per primitive type (sphere: random point normal).
- `stratified_samples(const hittable&, int sqrt_spp)` — stratified sample points (same scheme for all).
- `ray_color_plain(...)` — standalone copy of the bounce shading (same logic as `camera::ray_color`) used for secondary bounces.
- `ray_color_with_analyze_sw(...)` — ray_color_with_analyze-equivalent: same stat accumulation, but `d` measured from the side origin and `omega_sub` computed per hit as above; color ignored by caller.
- `analyze_scene_wide(const hittable_list& world, int samples_per_pixel, int max_depth, double illumination_threshold, const color& background = color(0,0,0))` — runs the full scene-wide pass and returns `std::map<int, VisibilityStats>`.

It reuses existing infrastructure: `collect_primitives`, `VisibilityStats`,
`world.hit`, material/pdf shading, and the `is_emissive()` light list.

## Usage

```cpp
#include "analysis/scene_wide.h"
#include "analysis/visibility.h"
#include <fstream>

auto stats = scene_wide::analyze_scene_wide(world,
                                            cam.samples_per_pixel, // same as camera spp
                                            cam.max_depth,
                                            /*illumination_threshold=*/1.0,
                                            cam.background);

std::ofstream out("scene_wide_visibility.md");
print_visibility_summary_md(out, stats);
```

- `samples_per_pixel`: the camera's samples-per-pixel value; effective sample
  count is `floor(sqrt(samples_per_pixel))^2` per side per primitive (same
  convention as the camera).
- `max_depth`: ray bounce depth (same meaning as the camera).
- `illumination_threshold`: channel-sum threshold for the lit test.
- Returns the same `std::map<int, VisibilityStats>` as the camera analysis, so
  the existing `print_visibility_summary_md` / `print_visibility_csv` work.

Entry point / CLI wiring is intentionally left out (to be added separately) so
existing behavior stays unchanged.
