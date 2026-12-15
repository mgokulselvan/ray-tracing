# Visibility Analysis — Math and Algorithm

This describes the algorithm **as currently implemented** in the updated
repository (`src/core/camera.h`: `render_and_analyze`,
`ray_color_with_analyze`; `src/analysis/visibility.h`: collection and
reporting; `src/main.cc`: CLI). It supersedes the older description in
`VISIBILITY_ANALYSIS.md`, which documents a previous separate
direct-light estimator that no longer runs (see "Stale code" below).

## Quantities

For each primitive (object) `i` the program reports:

| Symbol | Meaning |
|---|---|
| $A_{\text{total}}(i)$ | exact analytic surface area of the primitive |
| $A_{\text{vis}}(i)$ | surface area visible from the camera, estimated by primary-ray sampling |
| $A_{\text{proj}}(i)$ | visible area projected perpendicular to each view ray |
| $A_{\text{lit}}(i)$ | part of $A_{\text{vis}}(i)$ whose per-sample outgoing radiance estimate passes the threshold |
| $N_{\text{hits}}$, depth stats | hit counts and camera-distance statistics |

Scene totals are plain sums over objects (depth range = min/max over all hits).

## 1. Exact total area

Computed per primitive by `surface_area()`:

$$
A_{\text{sphere}} = 4\pi r^2
\qquad
A_{\text{quad}} = |\mathbf{u}\times\mathbf{v}|
\qquad
A_{\text{tri}} = \tfrac12\,|(\mathbf{b}-\mathbf{a})\times(\mathbf{c}-\mathbf{a})|
$$

Wrappers forward to children: `hittable_list` sums its objects,
`bvh_node` sums left+right (counting a single-object span once),
`translate`/`rotate_y`/`constant_medium` return their child's area.
`collect_primitives()` flattens the world to leaf primitives,
deduplicated by pointer, and these leaves initialise the per-object
statistic records (`total_area`).

## 2. Camera and pixel solid angle

From `camera::initialize()`:

$$
h = \max\!\left(1,\ \mathrm{int}\!\left(\tfrac{W}{\text{aspect}}\right)\right),
\qquad
H_{\text{vp}} = 2\tan\!\left(\tfrac{\theta_{\text{vfov}}}{2}\right) f,
\qquad
W_{\text{vp}} = H_{\text{vp}}\,\tfrac{W}{h}
$$

where $f$ is `focus_dist`. Pixel-step vectors on the viewport are
$\Delta\mathbf{u} = \mathbf{u}\,W_{\text{vp}}/W$ and
$\Delta\mathbf{v} = -\mathbf{v}\,H_{\text{vp}}/h$, so one pixel cell has area

$$
A_{\text{pix}} = |\Delta\mathbf{u}\times\Delta\mathbf{v}|
$$

For pixel $(i,j)$ with centre $\mathbf{P}_{ij}$ on the viewport, at distance
$r_{ij}=|\mathbf{P}_{ij}-\mathbf{C}|$ from the camera centre $\mathbf{C}$
(`lookfrom`), the pixel subtends the solid angle
$\Omega_{\text{pix}} \approx A_{\text{pix}}\cos\alpha_{ij}/r_{ij}^{2}$,
where $\cos\alpha_{ij} = \hat{\mathbf{P}_{ij}-\mathbf{C}}\cdot(-\mathbf{w})$
is the off-axis cosine ($\mathbf{w}$ points from `lookat` toward the camera).
Stratification splits the pixel into $s\times s$ sub-cells with
$s=\lfloor\sqrt{\text{spp}}\rfloor$; each sub-sample owns an equal share:

$$
\boxed{\;\omega_{\text{sub}} = \frac{\Omega_{\text{pix}}}{\text{spp}_{\text{eff}}},
\qquad \text{spp}_{\text{eff}} = \lfloor\sqrt{\text{spp}}\rfloor^{2}\;}
$$

(so requesting spp = 10 renders 9 effective samples).

## 3. Visible-area estimator (the core equation)

For each sub-sample, a stratified ray is generated
(`get_ray(i,j,s_i,s_j)`; in analyze mode the defocus disk is disabled so the
origin is the point $\mathbf{C}$):

$$
\mathbf{P}_s = \mathbf{P}_{00} + (i+o_x)\Delta\mathbf{u} + (j+o_y)\Delta\mathbf{v},
\qquad
\mathbf{D} = \mathbf{P}_s-\mathbf{C}
$$

with stratified offsets $o_x,o_y\in[-\tfrac12,\tfrac12]$ inside the pixel.
Note $\mathbf{D}$ is **not** unit length. The closest hit in
$t\in(0.001,\infty)$ (against the BVH `render_world`) gives point
$\mathbf{X}$, normal $\mathbf{n}$ (unit, flipped to face the ray), and the
primitive id. Define

$$
d = |\mathbf{X}-\mathbf{C}|, \qquad
\cos\theta = \bigl|\hat{\mathbf{D}}\cdot\hat{\mathbf{n}}\bigr|
$$

(the Euclidean distance is used, not `rec.t`, because $\mathbf{D}$ is not
normalised). A surface element $dA$ at distance $d$, tilted by $\theta$ to
the view ray, subtends solid angle $d\Omega = \cos\theta\,dA/d^{2}$.
Inverting gives the two patch areas credited to that primitive per sample:

$$
\boxed{\;\Delta A_{\text{proj}} = d^{2}\,\omega_{\text{sub}},
\qquad
\Delta A_{\text{surf}} = \frac{d^{2}\,\omega_{\text{sub}}}
{\max(\cos\theta,\ 0.01)}\;}
$$

and the reported quantities are the sums over all samples hitting primitive
$i$:

$$
A_{\text{proj}}(i)=\sum_{\text{hits on }i}\Delta A_{\text{proj}},
\qquad
A_{\text{vis}}(i)=\sum_{\text{hits on }i}\Delta A_{\text{surf}}
$$

Because sub-cells partition each pixel, samples tile the visible surface
without overlap: a ray hitting right next to another covers the neighbouring
tile, and duplicate exact hits have probability ~0. Occlusion is handled by
closest-hit only.

Sanity identities the estimator reproduces: a fully visible slanted quad
measures its full $|u\times v|$ area regardless of slant (the $1/\cos\theta$
term un-stretches edge-on patches), and a stationary sphere of radius $R$ at
centre distance $D$ measures the finite-distance visible cap
$2\pi R^{2}\left(1-\tfrac{R}{D}\right)$, *not* exactly a hemisphere.

## 4. Lit-visible area (current implementation)

Analysis runs **inside** the path tracer (`ray_color_with_analyze`), at the
first (primary) hit only. Statistics are accumulated there; all further
bounces use the ordinary `ray_color` and add nothing.

The outgoing-radiance estimate for that one sample is the renderer's own
importance-sampled estimate:

$$
\hat L_o = L_e \;+\; \frac{\text{attenuation}\;\cdot\;f_s(\omega_s)\;\cdot\;L_i(\omega_s)}
{p_{\text{mix}}(\omega_s)}
$$

- $L_e$ = `emitted(...)` of the hit material (0 for non-lights).
- Direction $\omega_s$ is generated from a 50/50 mixture
  $p_{\text{mix}} = \tfrac12 p_{\text{light}} + \tfrac12 p_{\text{scatter}}$.
- $p_{\text{light}}$ is sampled over `world.lights` (primitives flagged
  `is_emissive()` when added to the world). For quad/triangle lights the
  solid-angle pdf is the area-to-solid-angle conversion
  $p(\omega) = d_{\text{hit}}^{2}\big/\bigl(|\cos\theta_{\text{hit}}|\,A_{\text{light}}\bigr)$;
  for a sphere light it is uniform over the subtended cone,
  $p = 1\big/\bigl(2\pi(1-\sqrt{1-r^{2}/D^{2}})\bigr)$.
- $p_{\text{scatter}}$ / $f_s$: Lambertian uses the cosine lobe,
  $f_s = p_s = \max(0,\cos\theta)/\pi$; isotropic uses $1/(4\pi)$.

The patch is counted as lit when the **unweighted channel sum** of that
single-sample estimate reaches the user threshold $\tau$
(`--analyze <τ>`):

$$
\text{lit} \iff \hat L_{o,x}+\hat L_{o,y}+\hat L_{o,z} \;\ge\; \tau,
\qquad
A_{\text{lit}}(i) \;+=\; \Delta A_{\text{surf}}
$$

Consequences of this definition (by construction of the updated code):

- It thresholds **outgoing radiance of one Monte Carlo sample**, so it
  includes albedo (`attenuation`) and bounce light, and it is noisy at low spp.
- It is only evaluated on the `scatter` path above. Emissive surfaces
  (no scatter) and specular/`skip_pdf` materials (metal, dielectric) return
  before the lit test, so their `lit_visible_area` stays 0 even when bright.
- The threshold is in the scene's arbitrary emission units; it must be
  chosen per scene (e.g. Cornell scene 7 peaks at $E\approx2$ per channel
  sum well below large thresholds).

## 5. Algorithm (step by step)

1. Parse CLI (`main`): `--sample`, `--gltf2`, `--cam`, `--threads`,
   `--flashon`, `--render-out`, `--analyze <τ>`, `--analysis-out <file.md>`.
2. Build `world` (`hittable_list`); `add()` assigns each primitive an id and
   registers emissive primitives in `world.lights`.
3. Build `render_world = hittable_list(bvh_node(world))`, copy `lights`.
4. `collect_primitives(world)` → leaf primitives; initialise one
   `VisibilityStats` per primitive with `total_area = surface_area()`.
5. `camera::initialize()`; force `defocus_angle = 0` (point camera for rays;
   note it is set after `initialize()`, but `get_ray` checks the field live,
   so origins are at `C`; the original value is restored before returning).
   `spp_eff`, `A_pix` computed as in §2. Analyze rays pass `fixed_time=0`.
6. For each pixel $(i,j)$ compute $\omega_{\text{sub}}$ once (§2).
7. For each stratified sub-sample: generate ray, call
   `ray_color_with_analyze`:
   - closest hit → patch areas (§3) added to that primitive's stats;
   - hit/depth/front/back/clamped counters updated;
   - lit test (§4) may add $\Delta A_{\text{surf}}$ to `lit_visible_area`;
   - the returned colour continues the normal render (bounces via
     `ray_color`, importance-sampled with the light list), so the PPM render
     and the analysis are produced in the same pass.
8. Single-threaded loop, or an equal row split across `--threads` workers
   calling `renderByPartsAndAnalyze` (see caveat below).
9. Write the PPM (`--render-out`, default `out.ppm`), then
   `print_visibility_summary_md` writes the per-object table + scene totals
   to `--analysis-out` (default `visibility_summary.md`).

## 6. Approximation and implementation caveats (verified in current code)

- **Pixel solid angle** is evaluated at the pixel centre and held constant
  over its sub-samples (midpoint approximation).
- **Grazing clamp:** $\cos\theta$ is floored at 0.01; hits below that are
  counted in `clamped_frac` and bias the surface area slightly low
  (measured ≈ −0.6% on spheres).
- **Fixed — ray time:** analyze calls now pass `fixed_time=0`, so moving
  spheres are measured at $t=0$ (previously random shutter times).
- **Fixed — threaded stats race:** all workers share one
  `std::map<int,VisibilityStats>`, now guarded by a mutex
  (`camera::stats_mutex`); visible-patch and lit increments are applied
  in short locked sections. Verified: 1-thread vs 4-thread scene totals
  agree within sampling noise.
- **Fixed — sphere id:** `sphere::hit()` now sets `rec.object_id = id`
  (verified by probe: sphere id 7 → `object_id=7`, quad id 9 → `9`).
  Previously sphere hits accumulated under id −1 with `total_area` 0.
- **Fixed — no-light scenes:** with an empty light list the sampler now
  falls back to the material pdf alone (`lights_list_empty` check), and
  `hittable_list::random` guards the empty case. Verified:
  `--sample 2 --analyze` exits 0 (previously aborted, exit 134).
- **Removed stale code:** the earlier standalone estimator's `AreaLight`
  struct, `estimate_direct_illumination` declaration, and
  `diffuse_light::emission_color()` were deleted (no callers); the current
  lit test is the integrated one in §4. `print_visibility_csv` remains as a
  library helper but the CLI writes only Markdown. `VISIBILITY_ANALYSIS.md`
  has been updated to the current CLI/algorithm.
