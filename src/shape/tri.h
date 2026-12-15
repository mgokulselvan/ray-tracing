#ifndef TRI_H
#define TRI_H

#include "../core/hittable.h"
#include "../core/hittable_list.h"
#include "../appearance/material.h"

class tri : public hittable {

public:
    tri(const point3 &a, const point3 &b, const point3 &c,
        shared_ptr<material> mat) {

        this->a = a;
        this->b = b;
        this->c = c;
        this->mat = mat;

        interval x(
                   std::fmin(a.x(), std::fmin(b.x(), c.x())),
                   std::fmax(a.x(), std::fmax(b.x(), c.x()))
                  );

        interval y(
                   std::fmin(a.y(), std::fmin(b.y(), c.y())),
                   std::fmax(a.y(), std::fmax(b.y(), c.y()))
                  );

        interval z(
                   std::fmin(a.z(), std::fmin(b.z(), c.z())),
                   std::fmax(a.z(), std::fmax(b.z(), c.z()))
                  );

        const double delta = 0.0001;

        if (x.size() < delta) x = x.expand(delta);
        if (y.size() < delta) y = y.expand(delta);
        if (z.size() < delta) z = z.expand(delta);

        bbox = aabb(x, y, z);

        vec3 BA = b - a;
        vec3 CA = c - a;
        vec3 BAxCA = cross(BA, CA);
        area = 0.5 * BAxCA.length();
        hittable::area = area;
    }

    bool is_emissive() const override {
        return mat->is_emissive();
    }

    virtual bool hit(const ray &r, interval ray_t, hit_record &rec) const override {
        const double EPSILON = 1e-9;

        vec3 edge1 = b - a;
        vec3 edge2 = c - a;

        vec3 h = cross(r.direction(), edge2);

        double aa = dot(edge1, h);

        if (std::abs(aa) < EPSILON)
            return false;

        double f = 1.0 / aa;

        vec3 s = r.origin() - a;

        double u = f * dot(s, h);

        if (u < 0.0 || u > 1.0)
            return false;

        vec3 q = cross(s, edge1);

        double v = f * dot(r.direction(), q);

        if (v < 0.0 || u + v > 1.0)
            return false;

        double t = f * dot(edge2, q);

        if (!ray_t.surrounds(t))
            return false;

        rec.t = t;
        rec.p = r.at(t);
        rec.mat = mat;
        rec.object_id = id;

        vec3 outward_normal = unit_vector(cross(edge1, edge2));

        rec.set_face_normal(r, outward_normal);

        return true;
    }

    aabb bounding_box() const override { return bbox; }
    double surface_area() const override { return 0.5 * cross(b - a, c - a).length(); }
    shared_ptr<material> get_material() const override { return mat; }
    point3 vertex_a() const { return a; }
    point3 vertex_b() const { return b; }
    point3 vertex_c() const { return c; }
    vec3 face_normal() const { return unit_vector(cross(b - a, c - a)); }

    double pdf_value(const point3& origin, const vec3& direction) const override {
        hit_record rec;
        if (!this->hit(ray(origin, direction), interval(0.001, infinity), rec))
            return 0;

        auto distance_squared = rec.t * rec.t * direction.length_squared();
        auto cosine = std::fabs(dot(direction, rec.normal) / direction.length());

        return distance_squared / (cosine * area);
    }

    vec3 random(const point3& origin) const override {
        double r1 = random_double();
        double r2 = random_double();

        if (r1 + r2 > 1.0) {
            r1 = 1.0 - r1;
            r2 = 1.0 - r2;
        }

        point3 p = a + r1 * (b - a) + r2 * (c - a);

        return p - origin;
    }

private:
    point3 a, b, c;
    double area;
    aabb bbox;

};

#endif
