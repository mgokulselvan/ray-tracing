#ifndef NETWORK_REACH_H
#define NETWORK_REACH_H

#include "../core/hittable.h"
#include "../core/hittable_list.h"
#include "../core/ray.h"
#include "../core/interval.h"
#include "../core/vec3.h"
#include "../core/rtweekend.h"
#include "../shape/tri.h"
#include "../shape/quad.h"
#include "../appearance/material.h"
#include <vector>

namespace net_reach {

// Center of a primitive:
// - tri: vertex centroid (a+b+c)/3
// - quad: Q + (u+v)/2
// - other: bounding-box center
inline point3 hittable_center(const hittable& prim) {
    if (auto* tr = dynamic_cast<const tri*>(&prim)) {
        auto a = tr->vertex_a();
        auto b = tr->vertex_b();
        auto c = tr->vertex_c();
        return (a + b + c) * (1.0 / 3.0);
    }
    if (auto* q = dynamic_cast<const quad*>(&prim)) {
        auto Q = q->corner();
        auto u = q->edge_u();
        auto v = q->edge_v();
        return Q + (u + v) * 0.5;
    }
    auto bbox = prim.bounding_box();
    return point3((bbox.x.min + bbox.x.max) * 0.5,
                   (bbox.y.min + bbox.y.max) * 0.5,
                   (bbox.z.min + bbox.z.max) * 0.5);
}

// Propagate the ray r with the given energy.
// Returns true iff the propagation reaches a light (router).
// - no hit -> false
// - hit on a light -> true
// - hit on a surface at rec.p:
//     energy < 2  -> false (children would get energy 0)
//     else two children from rec.p, both with energy/2:
//       continuation: same direction as r
//       scatter: random unit direction
    inline bool propagate(const ray& r, double energy, const hittable& world, double threshold) {
    hit_record rec;
    if (!world.hit(r, interval(0.001, infinity), rec))
        return false;

    if (energy <= threshold)
        return false;

    if (rec.mat && rec.mat->is_emissive())
        return true;

    double child_energy = energy / 2;

    // continuation: same direction, from the hit point
    bool cont = propagate(ray(rec.p, r.direction(), r.time()),
                          child_energy, world, threshold);

    // scatter: random unit direction, from the hit point
    vec3 scatter_dir = random_unit_vector();
    bool scat = propagate(ray(rec.p, scatter_dir, r.time()),
                          child_energy, world, threshold);

    return cont || scat;
}

// Main check: does the host (host_origin) receive a signal from any router?
// For each router, send samples_per_pixel rays from host_origin toward the
// router's center; each ray starts with energy max_depth.
inline bool host_reachable(const hittable_list &world,
                           const point3 &host_origin, int samples_per_pixel,
                           int max_depth, double threshold
                          ) {
    for (const auto& router : world.lights) {
        point3 rc = hittable_center(*router);
        vec3 to_router = rc - host_origin;
        if (to_router.length_squared() < 1e-16)
            continue;
        vec3 dir = unit_vector(to_router);
        for (int i = 0; i < samples_per_pixel; i++) {
            ray r(host_origin, dir, 0.0);
            if (propagate(r, max_depth, world, threshold))
                return true;
        }
    }
    return false;
}

} // namespace net_reach

#endif
