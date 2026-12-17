#ifndef VISIBILITY_H
#define VISIBILITY_H

#include "../core/hittable.h"
#include "../core/hittable_list.h"
#include "../optimize/bvh.h"
#include "../shape/quad.h"
#include "../shape/tri.h"
#include "../shape/sphere.h"
#include "../appearance/material.h"
#include "../appearance/constant_medium.h"
#include <map>
#include <set>
#include <iomanip>

namespace vis_detail {
inline void collect_from_shared(const shared_ptr<hittable>& node,
                                std::vector<shared_ptr<hittable>>& out,
                                std::set<const hittable*>& seen) {
    if (!node || seen.count(node.get())) return;
    seen.insert(node.get());
    if (auto* list = dynamic_cast<hittable_list*>(node.get())) {
        for (auto& obj : list->objects) collect_from_shared(obj, out, seen);
        return;
    }
    if (auto* bvh = dynamic_cast<bvh_node*>(node.get())) {
        collect_from_shared(bvh->left_child(), out, seen);
        collect_from_shared(bvh->right_child(), out, seen);
        return;
    }
    if (auto* tr = dynamic_cast<const translate*>(node.get())) { collect_from_shared(tr->child_object(), out, seen); return; }
    if (auto* ry = dynamic_cast<const rotate_y*>(node.get())) { collect_from_shared(ry->child_object(), out, seen); return; }
    if (auto* cm = dynamic_cast<const constant_medium*>(node.get())) { collect_from_shared(cm->boundary_object(), out, seen); return; }
    out.push_back(node); // leaf primitive
}
} // namespace vis_detail

// Flatten a world (hittable_list, possibly containing bvh_node / translate /
// rotate_y / constant_medium / nested lists such as box()) into its leaf
// primitives, deduplicated by pointer. The top-level world must be a
// hittable_list (as all scenes in main.cc are), because a bare primitive
// reference carries no shared_ptr to hand back. Assigns ids to primitives
// that never went through hittable_list::add.
inline std::vector<shared_ptr<hittable>> collect_primitives(const hittable& world) {
    std::vector<shared_ptr<hittable>> out;
    std::set<const hittable*> seen;
    if (auto* list = dynamic_cast<const hittable_list*>(&world)) {
        for (auto& obj : list->objects) vis_detail::collect_from_shared(obj, out, seen);
    } else if (auto* bvh = dynamic_cast<const bvh_node*>(&world)) {
        vis_detail::collect_from_shared(bvh->left_child(), out, seen);
        vis_detail::collect_from_shared(bvh->right_child(), out, seen);
    } else if (auto* tr = dynamic_cast<const translate*>(&world)) {
        vis_detail::collect_from_shared(tr->child_object(), out, seen);
    } else if (auto* ry = dynamic_cast<const rotate_y*>(&world)) {
        vis_detail::collect_from_shared(ry->child_object(), out, seen);
    } else if (auto* cm = dynamic_cast<const constant_medium*>(&world)) {
        vis_detail::collect_from_shared(cm->boundary_object(), out, seen);
    }
    // A bare leaf primitive passed by reference cannot be recovered as a
    // shared_ptr; callers should pass the hittable_list world (see above).
    for (auto& prim : out) if (prim->id < 0) prim->id = next_object_id();
    return out;
}


// Scene-wide totals: sums over all objects; depth range spans all hits;
// front/clamped/depth_sum are hit-weighted (fractions computed from the sums).
inline VisibilityStats summarize_visibility(const std::map<int, VisibilityStats>& stats) {
    VisibilityStats t;
    t.id = -1;
    for (const auto& [id, st] : stats) {
        t.total_area += st.total_area;
        t.visible_area += st.visible_area;
        t.projected_area += st.projected_area;
        t.lit_visible_area += st.lit_visible_area;
        t.hits += st.hits;
        t.front_hits += st.front_hits;
        t.back_hits += st.back_hits;
        t.clamped_hits += st.clamped_hits;
        t.depth_sum += st.depth_sum;
        if (st.hits > 0) t.min_depth = std::fmin(t.min_depth, st.min_depth);
        t.max_depth = std::fmax(t.max_depth, st.max_depth);
    }
    if (t.hits == 0) t.min_depth = 0;
    return t;
}

inline void print_visibility_csv(std::ostream& out, const std::map<int, VisibilityStats>& stats) {
    out << "object_id,total_area,visible_area,projected_area,lit_visible_area,hits,front_frac,clamped_frac,min_depth,max_depth,mean_depth\n";
    out << std::setprecision(6) << std::fixed;
    for (const auto& [id, st] : stats) {
        double front_frac = st.hits ? double(st.front_hits) / double(st.hits) : 0.0;
        double clamped_frac = st.hits ? double(st.clamped_hits) / double(st.hits) : 0.0;
        double mean_depth = st.hits ? st.depth_sum / double(st.hits) : 0.0;
        double min_d = st.hits ? st.min_depth : 0.0;
        out << id << ',' << st.total_area << ',' << st.visible_area << ',' << st.projected_area << ','
            << st.lit_visible_area << ',' << st.hits << ',' << front_frac << ',' << clamped_frac << ','
            << min_d << ',' << st.max_depth << ',' << mean_depth << '\n';
    }
    VisibilityStats t = summarize_visibility(stats);
    double t_front = t.hits ? double(t.front_hits) / double(t.hits) : 0.0;
    double t_clamped = t.hits ? double(t.clamped_hits) / double(t.hits) : 0.0;
    double t_mean = t.hits ? t.depth_sum / double(t.hits) : 0.0;
    out << "TOTAL," << t.total_area << ',' << t.visible_area << ',' << t.projected_area << ','
        << t.lit_visible_area << ',' << t.hits << ',' << t_front << ',' << t_clamped << ','
        << t.min_depth << ',' << t.max_depth << ',' << t_mean << '\n';
}

// Markdown summary: per-object table followed by overall scene totals.
inline void print_visibility_summary_md(std::ostream& out, const std::map<int, VisibilityStats>& stats, bool total_area_yes = true) {
    out << "# Visibility summary\n\n";
    out << "| object_id | total_area | visible_area | projected_area | lit_visible_area | hits | front_frac | clamped_frac | min_depth | max_depth | mean_depth |\n";
    out << "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    out << std::setprecision(6) << std::fixed;
    for (const auto& [id, st] : stats) {
        double front_frac = st.hits ? double(st.front_hits) / double(st.hits) : 0.0;
        double clamped_frac = st.hits ? double(st.clamped_hits) / double(st.hits) : 0.0;
        double mean_depth = st.hits ? st.depth_sum / double(st.hits) : 0.0;
        double min_d = st.hits ? st.min_depth : 0.0;
        out << "| " << id << " | " << st.total_area << " | " << st.visible_area << " | " << st.projected_area
            << " | " << st.lit_visible_area << " | " << st.hits << " | " << front_frac << " | " << clamped_frac
            << " | " << min_d << " | " << st.max_depth << " | " << mean_depth << " |\n";
    }
    VisibilityStats t = summarize_visibility(stats);
    double t_front = t.hits ? double(t.front_hits) / double(t.hits) : 0.0;
    double t_clamped = t.hits ? double(t.clamped_hits) / double(t.hits) : 0.0;
    double t_mean = t.hits ? t.depth_sum / double(t.hits) : 0.0;
    out << "\n## Scene totals\n\n";
    if (total_area_yes)
        out << "- total_area=" << t.total_area << "\n";
    out << "- visible_area=" << t.visible_area << "\n";
    out << "- projected_area=" << t.projected_area << "\n";
    out << "- lit_visible_area=" << t.lit_visible_area << "\n";
    out << "- hits=" << t.hits << "\n";
    out << "- front_frac=" << t_front << "\n";
    // out << "- clamped_frac=" << t_clamped << "\n";
    out << "- min_depth=" << t.min_depth << "\n";
    out << "- max_depth=" << t.max_depth << "\n";
    out << "- mean_depth=" << t_mean << "\n";
    out << "- objects=" << stats.size() << "\n";
}

#endif
