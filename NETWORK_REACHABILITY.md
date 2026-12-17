# Network Reachability — Proof of Concept

## What it does

A check (no render) that answers one question: **does the camera (the "host")
receive a signal from any light source (a "router")?**

The answer is a single line: `reachable` or `not reachable`.

The scene is used as-is. Rays are cast with the existing ray logic
(`world.hit`, closest-hit, same `hit_record` handling). No image is produced.

## Definitions

- **host** — the camera center (`host_origin`). All rays originate there.
- **router** — an emissive primitive (a light source, i.e. anything with
  `mat->is_emissive() == true`, e.g. a `diffuse_light` on a quad/triangle).
- **ray** — `(origin, direction, time)`. Directions are unit vectors.
- **energy** — an integer "bounce budget" for a ray. Initial rays get
  `max_depth`; each time a ray hits a surface, its two children get
  `energy / 2` (integer division). Rays die when their energy would drop
  below 1.

## Algorithm

### 1. Initial rays

For each router `R` (in `world.lights`):

- compute `c_R` = center of primitive `R` (see `hittable_center`),
- send `samples_per_pixel` rays from the host origin toward `c_R`:
  direction `d = unit(c_R - host_origin)`,
- each ray starts with energy `max_depth`.

### 2. Propagation of one ray

`propagate(ray r, int energy, const hittable& world)` returns true iff the
ray's propagation reaches a router.

1. Find the first hit of `r` with `world.hit(r, interval(0.001, infinity), rec)`.
   - No hit → return false (dead end).
2. If the hit is on a light (router) — `rec.mat->is_emissive()` — return true
   (the signal was received).
3. Otherwise the ray hit a surface at point `rec.p`:
   - If `energy < 2`, return false (children would get energy 0).
   - Else, with `child_energy = energy / 2`, create two child rays, both
     starting at `rec.p`:
     - **continuation**: same direction as the parent ray,
       origin `rec.p`, energy `child_energy`;
     - **scatter**: random unit direction (uniform over the sphere,
       `random_unit_vector()`), origin `rec.p`, energy `child_energy`.
   - Return true if either child (recursively) reaches a router.

The recursion terminates because `child_energy < energy` for `energy >= 2`.

### 3. Result

`host_reachable(world, host_origin, samples_per_pixel, max_depth)` returns true
iff any initial ray (or any descendant of any initial ray) reaches a router.

## Math

- Initial ray direction: `d = (c_R - H) / |c_R - H|`, where `H` is the host
  origin.
- Energy halving: if a ray with energy `E` hits a surface, each child gets
  `E_child = floor(E/2)`.
- The `0.001` lower bound on the hit interval avoids re-hitting the surface
  at the ray origin (the child rays start on the surface at `rec.p`).
- Scatter direction is uniform on the unit sphere.

## Intuition

Think of the host firing rays at each router. When a ray hits a surface,
instead of bouncing off it normally, the signal splits in two: one continues
straight through (same direction), one scatters in a random direction. Both
carry half the energy. A signal counts as received as soon as any ray reaches
a router (light source).

## Implementation

New file: `src/analysis/network_reach.h` (header-only, like the rest of the
project). Only new functions are added; no existing file is modified.

Functions (namespace `net_reach`):

- `point3 hittable_center(const hittable& prim)` — center of a primitive:
  - `tri`: vertex centroid `(a+b+c)/3`;
  - `quad`: `Q + (u+v)/2`;
  - other: bounding-box center.
- `bool propagate(const ray& r, int energy, const hittable& world)` — the
  propagation described above.
- `bool host_reachable(const hittable_list& world, const point3& host_origin,
                       int samples_per_pixel, int max_depth)` — main check.

The entry point (CLI wiring) is not added yet; call
`net_reach::host_reachable(world, host_origin, samples_per_pixel, max_depth)`
from C++ once the world and camera origin are known.

## Usage (planned)

```cpp
#include "analysis/network_reach.h"

bool ok = net_reach::host_reachable(world, cam.lookfrom,
                                    cam.samples_per_pixel, cam.max_depth);
// print "reachable" if ok, else "not reachable"
```
