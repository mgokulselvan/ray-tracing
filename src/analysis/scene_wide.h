#ifndef SCENE_WIDE_H
#define SCENE_WIDE_H

#include "../core/hittable.h"
#include "../core/hittable_list.h"
#include "../core/ray.h"
#include "../core/interval.h"
#include "../core/vec3.h"
#include "../core/rtweekend.h"
#include "../core/pdf.h"
#include "../shape/tri.h"
#include "../shape/quad.h"
#include "../shape/sphere.h"
#include "../appearance/material.h"
#include "visibility.h"

#include <map>
#include <vector>
#include <cmath>
#include <memory>

namespace scene_wide {

inline bool lights_list_empty(const hittable& lights) {
    auto* list = dynamic_cast<const hittable_list*>(&lights);
    return list && list->objects.empty();
}

// Center of a primitive (per type).
inline point3 primitive_center(const hittable& prim) {
    if (auto* tr = dynamic_cast<const tri*>(&prim)) {
        return (tr->vertex_a() + tr->vertex_b() + tr->vertex_c()) * (1.0 / 3.0);
    }
    if (auto* q = dynamic_cast<const quad*>(&prim)) {
        return q->corner() + (q->edge_u() + q->edge_v()) * 0.5;
    }
    auto bbox = prim.bounding_box();
    return point3((bbox.x.min + bbox.x.max) * 0.5,
                  (bbox.y.min + bbox.y.max) * 0.5,
                  (bbox.z.min + bbox.z.max) * 0.5);
}

// Normal of a primitive (per type).
// sphere: normal at a random point on the sphere.
inline vec3 primitive_normal(const hittable& prim) {
    if (auto* tr = dynamic_cast<const tri*>(&prim)) return tr->face_normal();
    if (auto* q = dynamic_cast<const quad*>(&prim)) return q->face_normal();
    return random_unit_vector();
}

// Stratified sample points over the primitive's hittable region.
// Uses the existing stratified convention (random offsets in a unit square),
// same scheme for all primitives. n = sqrt_spp * sqrt_spp samples.
inline std::vector<point3> stratified_samples(const hittable& prim, int sqrt_spp) {
    std::vector<point3> pts;
    if (sqrt_spp < 1) sqrt_spp = 1;
    double inv = 1.0 / double(sqrt_spp);
    pts.reserve(std::size_t(sqrt_spp) * std::size_t(sqrt_spp));

    if (auto* tr = dynamic_cast<const tri*>(&prim)) {
        point3 a = tr->vertex_a();
        point3 b = tr->vertex_b();
        point3 c = tr->vertex_c();
        for (int sj = 0; sj < sqrt_spp; sj++) {
            for (int si = 0; si < sqrt_spp; si++) {
                double u = (si + random_double()) * inv;
                double v = (sj + random_double()) * inv;
                // fold to keep inside the triangle (u>=0,v>=0,u+v<=1)
                if (u + v > 1.0) { u = 1.0 - u; v = 1.0 - v; }
                pts.push_back(a + u * (b - a) + v * (c - a));
            }
        }
        return pts;
    }

    if (auto* q = dynamic_cast<const quad*>(&prim)) {
        point3 Q = q->corner();
        vec3 u = q->edge_u();
        vec3 v = q->edge_v();
        for (int sj = 0; sj < sqrt_spp; sj++) {
            for (int si = 0; si < sqrt_spp; si++) {
                double alpha = (si + random_double()) * inv;
                double beta = (sj + random_double()) * inv;
                pts.push_back(Q + alpha * u + beta * v);
            }
        }
        return pts;
    }

    // sphere (and fallback): stratified over uv -> direction on the sphere.
    auto bbox = prim.bounding_box();
    point3 c((bbox.x.min + bbox.x.max) * 0.5,
             (bbox.y.min + bbox.y.max) * 0.5,
             (bbox.z.min + bbox.z.max) * 0.5);
    double radius = (bbox.x.max - bbox.x.min) * 0.5;
    for (int sj = 0; sj < sqrt_spp; sj++) {
        for (int si = 0; si < sqrt_spp; si++) {
            double u = (si + random_double()) * inv; // [0,1)
            double v = (sj + random_double()) * inv; // [0,1)
            double phi = 2 * pi * u;
            double theta = std::acos(1.0 - 2.0 * v); // uniform on sphere
            vec3 dir(std::sin(theta) * std::cos(phi),
                     std::sin(theta) * std::sin(phi),
                     std::cos(theta));
            pts.push_back(c + radius * dir);
        }
    }
    return pts;
}

// Same shading/bounce logic as camera::ray_color (used for bounces after the
// primary hit, so the primary-hit stats come from the ray_color_with_analyze
// equivalent below). Kept as a standalone copy to avoid changing existing code.
inline color ray_color_plain(const ray& r, int depth,
                             const hittable_list& world,
                             const hittable& lights,
                             const color& background) {
    if (depth <= 0)
        return color(0,0,0);

    hit_record rec;
    if (!world.hit(r, interval(0.001, infinity), rec))
        return background;

    scatter_record srec;
    color color_from_emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

    if (!rec.mat->scatter(r, rec, srec))
        return color_from_emission;

    if (srec.skip_pdf) {
        return srec.attenuation * ray_color_plain(srec.skip_pdf_ray, depth-1, world, lights, background);
    }

    shared_ptr<pdf> sampling_pdf;
    if (lights_list_empty(lights)) {
        sampling_pdf = srec.pdf_ptr;
    } else {
        auto light_ptr = make_shared<hittable_pdf>(lights, rec.p);
        sampling_pdf = make_shared<mixture_pdf>(light_ptr, srec.pdf_ptr);
    }

    ray scattered = ray(rec.p, sampling_pdf->generate(), r.time());
    double pdf_value = sampling_pdf->value(scattered.direction());

    double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);

    color sample_color = ray_color_plain(scattered, depth-1, world, lights, background);
    color color_from_scatter =
        (srec.attenuation * scattering_pdf * sample_color) / pdf_value;

    return color_from_emission + color_from_scatter;
}

// ray_color_with_analyze-equivalent for the scene-wide pass.
// Same stat accumulation as camera::ray_color_with_analyze, but:
//  - distance d is measured from ray_origin_ref (O_side), not the camera
//  - omega_sub is computed per hit: cos_theta * dA_cell / (d*d)
//  - no mutex (single-threaded use)
// The emitted color is computed (same bounce logic) but callers may ignore it.
inline color ray_color_with_analyze_sw(const ray& r, int depth,
                                       const hittable_list& world,
                                       const hittable& lights,
                                       const point3& ray_origin_ref,
                                       double dA_cell,
                                       double cos_floor,
                                       std::map<int, VisibilityStats>* stats,
                                       double illumination_threshold,
                                       const color& background) {
    if (depth <= 0)
        return color(0,0,0);

    hit_record rec;
    if (!world.hit(r, interval(0.001, infinity), rec))
        return background;

    scatter_record srec;
    color color_from_emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

    color final(0,0,0);

    int hit_id = rec.object_id;
    double d = (rec.p - ray_origin_ref).length();
    double cos_theta = std::fabs(dot(-unit_vector(r.direction()), unit_vector(rec.normal)));
    double omega_sub = (d > 1e-16) ? (cos_theta * dA_cell / (d * d)) : 0.0;
    double projected = d * d * omega_sub;
    double surface = projected / std::max(cos_theta, cos_floor);

    {
        auto& st = (*stats)[hit_id];
        st.id = hit_id;
        st.visible_area += surface;
        st.projected_area += projected;
        st.hits++;
        if (rec.front_face) st.front_hits++; else st.back_hits++;
        if (cos_theta < cos_floor) st.clamped_hits++;
        st.depth_sum += d;
        st.min_depth = std::fmin(st.min_depth, d);
        st.max_depth = std::fmax(st.max_depth, d);
    }

    if (!rec.mat->scatter(r, rec, srec)) {
        final = color_from_emission;
    } else if (srec.skip_pdf) {
        final = srec.attenuation * ray_color_plain(srec.skip_pdf_ray, depth-1, world, lights, background);
    } else {
        shared_ptr<pdf> sampling_pdf;
        if (lights_list_empty(lights)) {
            sampling_pdf = srec.pdf_ptr;
        } else {
            auto light_ptr = make_shared<hittable_pdf>(lights, rec.p);
            sampling_pdf = make_shared<mixture_pdf>(light_ptr, srec.pdf_ptr);
        }

        ray scattered = ray(rec.p, sampling_pdf->generate(), r.time());
        double pdf_value = sampling_pdf->value(scattered.direction());

        double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);

        color sample_color = ray_color_plain(scattered, depth-1, world, lights, background);
        color color_from_scatter =
            (srec.attenuation * scattering_pdf * sample_color) / pdf_value;

        final = color_from_emission + color_from_scatter;
    }

    double lum = final.x() + final.y() + final.z();
    if (lum >= illumination_threshold) {
        (*stats)[hit_id].lit_visible_area += surface;
    }

    return final;
}

// Scene-wide analysis (additive, no camera POV).
// For each leaf primitive: center c, normal n; two side origins O± = c ± n*1;
// stratified sample points p over the primitive (count = sqrt(spp)*sqrt(spp));
// for each side and each sample: ray from O_side toward p, processed with the
// same stat logic as render_and_analyze (ray_color_with_analyze equivalent).
// The emitted color is ignored; stats are returned.
inline std::map<int, VisibilityStats>
analyze_scene_wide(const hittable_list& world,
                   int samples_per_pixel,
                   int max_depth,
                   double illumination_threshold,
                   const color& background = color(0,0,0)) {
    std::vector<shared_ptr<hittable>> prims = collect_primitives(world);

    std::map<int, VisibilityStats> stats;
    for (auto& prim : prims) {
        if (prim->id < 0) prim->id = next_object_id();
        auto& st = stats[prim->id];
        st.id = prim->id;
        st.total_area = prim->surface_area();
    }

    // lights list (same as render paths)
    hittable_list lights;
    for (const auto& light : world.lights) lights.add(light);

    int sqrt_spp = int(std::sqrt(std::max(1, samples_per_pixel)));
    if (sqrt_spp < 1) sqrt_spp = 1;
    int n_samples = sqrt_spp * sqrt_spp;
    const double cos_floor = 0.01;

    for (auto& prim : prims) {
        point3 c = primitive_center(*prim);
        vec3 n = primitive_normal(*prim);
        if (n.near_zero()) n = vec3(0,1,0);
        n = unit_vector(n);

        double total_area = prim->surface_area();
        double dA_cell = (n_samples > 0) ? (total_area / double(n_samples)) : 0.0;

        std::vector<point3> samples = stratified_samples(*prim, sqrt_spp);

        for (int side = -1; side <= 1; side += 2) {
            point3 origin = c + double(side) * n; // O± = c ± n*1
            for (const auto& p : samples) {
                vec3 dir = p - origin;
                if (dir.length_squared() < 1e-20) continue;
                ray r(origin, dir, 0.0);
                // process with the same stat logic as render_and_analyze
                (void)ray_color_with_analyze_sw(r, max_depth, world, lights,
                                                origin, dA_cell, cos_floor,
                                                &stats, illumination_threshold,
                                                background);
            }
        }
    }

    return stats;
}

} // namespace scene_wide

#endif
