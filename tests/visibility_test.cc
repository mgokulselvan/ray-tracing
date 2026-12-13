// Tests for visibility analysis. Build/run:
//   g++ -std=c++17 -I src tests/visibility_test.cc src/external/tiny_gltf/tiny_gltf_v3.c -o /tmp/opencode/visibility_test && /tmp/opencode/visibility_test
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include "core/rtweekend.h"
#include "core/camera.h"
#include "core/hittable_list.h"
#include "shape/sphere.h"
#include "shape/quad.h"
#include "shape/tri.h"
#include "appearance/material.h"
#include "appearance/constant_medium.h"
#include "optimize/bvh.h"
#include "analysis/visibility.h"

static int failures = 0;
static int checks = 0;
#define CHECK(cond, msg) do { checks++; if (!(cond)) { failures++; std::printf("FAIL: %s (line %d)\n", msg, __LINE__); } else { std::printf("ok: %s\n", msg); } } while (0)
static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

static camera make_cam(point3 from, point3 at, int width, int spp) {
    camera cam;
    cam.aspect_ratio = 1.0;
    cam.image_width = width;
    cam.samples_per_pixel = spp;
    cam.max_depth = 1;
    cam.vfov = 40;
    cam.lookfrom = from;
    cam.lookat = at;
    cam.vup = vec3(0, 1, 0);
    cam.defocus_angle = 0;
    cam.background = color(0, 0, 0);
    return cam;
}

int main() {
    std::srand(42); // deterministic test runs only; production stays unseeded

    // ---- surface_area() analytic values ----
    auto mat = make_shared<lambertian>(color(0.7, 0.3, 0.1));
    auto sph = make_shared<sphere>(point3(0, 0, 0), 2.0, mat);
    CHECK(near(sph->surface_area(), 4 * pi * 4, 1e-9), "sphere total area = 4*pi*r^2");

    auto qd = make_shared<quad>(point3(-1, -1, 0), vec3(2, 0, 0), vec3(0, 2, 0), mat);
    CHECK(near(qd->surface_area(), 4.0, 1e-9), "quad total area = |u x v| = 4");

    auto tr = make_shared<tri>(point3(0, 0, 0), point3(2, 0, 0), point3(0, 0, 3), mat);
    CHECK(near(tr->surface_area(), 3.0, 1e-9), "tri total area = 0.5*|cross| = 3");

    // ---- IDs: distinct on add, carried in hit_record ----
    hittable_list world;
    world.add(sph);
    world.add(qd);
    CHECK(sph->id >= 0 && qd->id >= 0 && sph->id != qd->id, "objects get distinct ids on add");
    hit_record rec;
    bool hit_sphere = sph->hit(ray(point3(0, 0, 10), vec3(0, 0, -1)), interval(0.001, infinity), rec);
    CHECK(hit_sphere && rec.object_id == sph->id, "hit_record carries sphere id");

    // ---- single sphere: visible cap from finite distance D is
    //      2*pi*r^2*(1 - r/D)  (tangent-point cap, NOT the hemisphere).
    //      For r=2, D=10: 2*pi*4*0.8 = 20.106. ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 0), 2.0, mat);
        w.add(s);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 200, 100);
        auto prims = collect_primitives(w);
        auto stats = cam.analyze_visible_area(w, prims, {}, 1.0);
        auto it = stats.find(s->id);
        CHECK(it != stats.end(), "sphere stats present");
        if (it != stats.end()) {
            std::printf("  sphere total=%.3f visible=%.3f projected=%.3f hits=%ld clamped=%ld\n",
                        it->second.total_area, it->second.visible_area, it->second.projected_area,
                        it->second.hits, it->second.clamped_hits);
            CHECK(near(it->second.total_area, 4 * pi * 4, 0.01), "sphere stats total = 50.265");
            CHECK(near(it->second.visible_area, 2 * pi * 4 * 0.8, 0.03 * 2 * pi * 4 * 0.8), "sphere visible ~= cap 20.106 (+/-3%)");
            CHECK(it->second.projected_area < it->second.visible_area, "sphere projected < visible (slant stretches surface)");
            CHECK(std::isfinite(it->second.visible_area), "sphere visible is finite");
        }
    }

    // ---- convergence: higher resolution sphere visible area agrees ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 0), 2.0, mat);
        w.add(s);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 400, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        double v = stats[s->id].visible_area;
        std::printf("  sphere400 visible=%.3f\n", v);
        CHECK(near(v, 2 * pi * 4 * 0.8, 0.03 * 2 * pi * 4 * 0.8), "sphere visible at 400px within 3% of cap 20.106");
    }

    // ---- far sphere: projected area -> pi*r^2, visible -> cap 2*pi*r^2*(1-r/D) ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 0), 1.0, mat);
        w.add(s);
        camera cam = make_cam(point3(0, 0, 50), point3(0, 0, 0), 400, 100);
        cam.vfov = 10;
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        auto& st = stats[s->id];
        std::printf("  far sphere visible=%.3f projected=%.3f\n", st.visible_area, st.projected_area);
        CHECK(near(st.visible_area, 2 * pi * (1 - 1.0 / 50), 0.03 * 2 * pi), "far sphere visible ~= cap 6.158 (+/-3%)");
        CHECK(near(st.projected_area, pi, 0.06 * pi), "far sphere projected ~= pi*r^2 (+/-6%)");
    }

    // ---- quad fully facing camera: visible ~= total ----
    {
        hittable_list w;
        auto q = make_shared<quad>(point3(-1, -1, 0), vec3(2, 0, 0), vec3(0, 2, 0), mat);
        w.add(q);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 200, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        auto it = stats.find(q->id);
        CHECK(it != stats.end() && near(it->second.visible_area, 4.0, 0.03 * 4),
              "facing quad visible ~= total area 4 (+/-3%)");
    }

    // ---- occlusion: rear sphere mostly hidden ----
    {
        hittable_list w;
        auto front = make_shared<sphere>(point3(0, 0, 2), 1.0, mat);
        auto rear = make_shared<sphere>(point3(0, 0, -2), 1.0, mat);
        w.add(front); w.add(rear);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 200, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        double fv = stats[front->id].visible_area, rv = stats[rear->id].visible_area;
        std::printf("  occlusion front=%.3f rear=%.3f\n", fv, rv);
        CHECK(rv < 0.25 * fv, "rear sphere visible << front sphere (occluded)");
    }

    // ---- BVH wrapping preserves ids and visibility ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 0), 2.0, mat);
        w.add(s);
        hittable_list bvh_world(make_shared<bvh_node>(w));
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 200, 100);
        auto prims = collect_primitives(bvh_world);
        CHECK(prims.size() == 1 && prims[0] == s, "collect_primitives unwraps BVH to the sphere once");
        auto stats = cam.analyze_visible_area(bvh_world, prims, {}, 1.0);
        CHECK(stats.count(s->id) && near(stats[s->id].visible_area, 2 * pi * 4 * 0.8, 0.03 * 2 * pi * 4 * 0.8),
              "BVH sphere visible ~= cap 20.106 (+/-3%)");
    }

    // ---- box(): 6 quads collected, total = box surface area ----
    {
        auto b = box(point3(0, 0, 0), point3(1, 2, 3), mat);
        auto prims = collect_primitives(*b);
        double total = 0; for (auto& p : prims) total += p->surface_area();
        CHECK(prims.size() == 6, "box collects 6 quads");
        CHECK(near(total, 2.0 * (1*2 + 1*3 + 2*3), 1e-9), "box total area = 22");
    }

    // ---- behind camera: visible = 0 ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 15), 1.0, mat); // behind camera (camera looks toward -z)
        w.add(s);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 100, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        CHECK(stats[s->id].visible_area == 0.0 && stats[s->id].hits == 0, "object behind camera: visible 0, hits 0");
    }

    // ---- empty world: no stats, no crash ----
    {
        hittable_list w;
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 50, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        CHECK(stats.empty(), "empty world -> empty stats");
    }

    // ---- grazing quad: finite area (clamped cos), no inf/nan ----
    {
        hittable_list w;
        // quad almost edge-on: its plane nearly contains the view direction
        auto q = make_shared<quad>(point3(-1, -1, 0), vec3(2, 0, 0), vec3(0, 0.01, 2), mat);
        w.add(q);
        camera cam = make_cam(point3(0, 0, 10), point3(0, 0, 0), 200, 100);
        auto stats = cam.analyze_visible_area(w, collect_primitives(w), {}, 1.0);
        auto& st = stats[q->id];
        std::printf("  grazing visible=%.4f clamped=%ld hits=%ld\n", st.visible_area, st.clamped_hits, st.hits);
        CHECK(std::isfinite(st.visible_area), "grazing quad visible area finite");
    }

    // ---- illumination: floor + quad light above ----
    {
        auto floor_mat = make_shared<lambertian>(color(0.7, 0.7, 0.7));
        auto light_mat = make_shared<diffuse_light>(color(15, 15, 15));
        hittable_list w;
        auto floorq = make_shared<quad>(point3(-5, 0, -5), vec3(0, 0, 10), vec3(10, 0, 0), floor_mat);
        auto lightq = make_shared<quad>(point3(-2, 10, -2), vec3(4, 0, 0), vec3(0, 0, 4), light_mat);
        w.add(floorq); w.add(lightq);
        auto prims = collect_primitives(w);
        auto lights = collect_area_lights(prims);
        CHECK(lights.size() == 1, "one quad light collected");
        if (!lights.empty()) CHECK(near(lights[0].area, 16.0, 1e-9), "light area = 16");

        camera cam = make_cam(point3(0, 15, 15), point3(0, 0, 0), 200, 100);
        auto stats = cam.analyze_visible_area(w, prims, lights, 1.0);
        double lit = stats[floorq->id].lit_visible_area;
        double vis = stats[floorq->id].visible_area;
        std::printf("  floor visible=%.3f lit(>=1.0)=%.3f\n", vis, lit);
        CHECK(lit > 0.0, "some floor area lit above threshold 1.0");
        CHECK(lit < vis, "lit area < visible area (edges dimmer)");

        // direct illumination at floor center (below light): E = 15*1*1*16/100 = 2.4
        color e = estimate_direct_illumination(point3(0, 0, 0), vec3(0, 1, 0), w, lights, 16);
        std::printf("  E at floor center = (%.3f, %.3f, %.3f)\n", e.x(), e.y(), e.z());
        CHECK(near(e.x(), 2.4, 0.35), "E at center ~= 2.4 (+/-0.35)");

        // huge threshold: nothing counts as lit
        auto stats2 = cam.analyze_visible_area(w, prims, lights, 1e9);
        CHECK(stats2[floorq->id].lit_visible_area == 0.0, "threshold 1e9 -> lit area 0");

        // occluder between light and floor center blocks illumination there
        hittable_list w2;
        auto floor2 = make_shared<quad>(point3(-5, 0, -5), vec3(0, 0, 10), vec3(10, 0, 0), floor_mat);
        auto light2 = make_shared<quad>(point3(-2, 10, -2), vec3(4, 0, 0), vec3(0, 0, 4), light_mat);
        auto blocker = make_shared<sphere>(point3(0, 5, 0), 2.5, floor_mat);
        w2.add(floor2); w2.add(light2); w2.add(blocker);
        auto lights2 = collect_area_lights(collect_primitives(w2));
        color e2 = estimate_direct_illumination(point3(0, 0, 0), vec3(0, 1, 0), w2, lights2, 16);
        std::printf("  E blocked = (%.3f, %.3f, %.3f)\n", e2.x(), e2.y(), e2.z());
        CHECK(e2.x() < 0.5 * e.x(), "occluder reduces E at center by >50%");
    }

    // ---- illumination on a back-facing quad (geometric normal away from camera) ----
    {
        // Same floor+light as above, but floor edges swapped so its geometric
        // normal points DOWN; camera sees its back face. The visible side is
        // the top, so it must still count as lit.
        hittable_list w;
        auto flipped = make_shared<quad>(point3(-5, 0, -5), vec3(10, 0, 0), vec3(0, 0, 10),
                                         make_shared<lambertian>(color(0.7, 0.7, 0.7)));
        auto lightq = make_shared<quad>(point3(-2, 10, -2), vec3(4, 0, 0), vec3(0, 0, 4),
                                        make_shared<diffuse_light>(color(15, 15, 15)));
        w.add(flipped); w.add(lightq);
        camera cam = make_cam(point3(0, 15, 15), point3(0, 0, 0), 200, 100);
        auto prims = collect_primitives(w);
        auto stats = cam.analyze_visible_area(w, prims, collect_area_lights(prims), 1.0);
        std::printf("  flipped floor visible=%.3f lit=%.3f back_hits=%ld\n",
                    stats[flipped->id].visible_area, stats[flipped->id].lit_visible_area, stats[flipped->id].back_hits);
        CHECK(stats[flipped->id].back_hits > 0, "flipped floor is hit on back face");
        CHECK(stats[flipped->id].lit_visible_area > 0.5 * stats[flipped->id].visible_area,
              "flipped floor lit area > 50% of visible");
    }

    // ---- constant_medium dedup in collect ----
    {
        hittable_list w;
        auto s = make_shared<sphere>(point3(0, 0, 0), 1.0, mat);
        auto cm = make_shared<constant_medium>(s, 0.1, color(0, 0, 0));
        w.add(cm);
        auto prims = collect_primitives(w);
        CHECK(prims.size() == 1 && prims[0] == s, "constant_medium unwraps to boundary once");
    }

    // ---- scene totals + markdown summary ----
    {
        std::map<int, VisibilityStats> m;
        VisibilityStats a; a.id = 0; a.total_area = 10; a.visible_area = 4; a.projected_area = 3;
        a.lit_visible_area = 1; a.hits = 100; a.front_hits = 60; a.clamped_hits = 5; a.depth_sum = 500; a.min_depth = 2; a.max_depth = 8;
        VisibilityStats b; b.id = 1; b.total_area = 20; b.visible_area = 6; b.projected_area = 5;
        b.lit_visible_area = 2; b.hits = 300; b.front_hits = 300; b.clamped_hits = 0; b.depth_sum = 3000; b.min_depth = 5; b.max_depth = 20;
        m[0] = a; m[1] = b;
        VisibilityStats t = summarize_visibility(m);
        CHECK(near(t.total_area, 30, 1e-9) && near(t.visible_area, 10, 1e-9) && near(t.projected_area, 8, 1e-9)
              && near(t.lit_visible_area, 3, 1e-9) && t.hits == 400, "scene totals sum all objects");
        CHECK(near(t.min_depth, 2, 1e-9) && near(t.max_depth, 20, 1e-9), "scene totals depth range = min/max over objects");
        std::stringstream ss; print_visibility_csv(ss, m);
        CHECK(ss.str().find("\nTOTAL,30.000000,10.000000,8.000000,3.000000,400,") != std::string::npos,
              "CSV ends with TOTAL row");
        std::stringstream md; print_visibility_summary_md(md, m);
        CHECK(md.str().find("## Scene totals") != std::string::npos
              && md.str().find("total_area=30.000000") != std::string::npos,
              "markdown summary contains scene totals");
    }

    std::printf("\n%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
