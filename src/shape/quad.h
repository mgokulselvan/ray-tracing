#ifndef QUAD_H
#define QUAD_H

#include "../appearance/material.h"
#include "../core/hittable.h"
#include "../core/hittable_list.h"

class quad : public hittable{

public:
    quad(const point3& Q, const vec3& u, const vec3& v, shared_ptr<material> mat) : Q(Q), u(u), v(v), mat(mat){
        auto n = cross(u, v);
        normal = unit_vector(n);
        D = dot(normal, Q);
        w = n/dot(n,n);
        area = n.length();
        hittable::area = area;
        set_bounding_box();
    }

    virtual void set_bounding_box() {
        //compute bounding box of all four vertices
        auto bbox_diagonal1 = aabb(Q, Q+u+v);
        auto bbox_diagonal2 = aabb(Q+u, Q+v);
        bbox = aabb(bbox_diagonal1, bbox_diagonal2);

    }

    double surface_area() const override { return cross(u, v).length(); }
    shared_ptr<material> get_material() const override { return mat; }
    point3 corner() const { return Q; }
    vec3 edge_u() const { return u; }
    vec3 edge_v() const { return v; }
    vec3 face_normal() const { return normal; }
    bool is_emissive() const override {
        return mat->is_emissive();
    }

    aabb bounding_box() const override { return bbox; }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        auto denom = dot(normal, r.direction());

        if(std::fabs(denom)<1e-8)//ray doesnt hit the plane if its parallel to it
            return false;

        //no hit if the hit point is outside the interval
        auto t = (D - dot(normal, r.origin())) / denom;
        if(!ray_t.contains(t))
            return false;

        //determine if the ray hit the actual quadrilateral or just the plane containing it
        //finding the point of ray at the time of intersection with the plane
        auto intersection = r.at(t);
        vec3 planar_hitpt_vector = intersection - Q;
        //if P is the point of intersection of the ray at "t" on the plane containing the quad
        //P = Q + alpha*v + beta*u
        //calculating the alpha and beta here, which is like coordinates of the point on the quad, alpha and beta range from [0,1] , when both are 0,0 its bottom left of quad, 1,1 being top right of the quad
        auto alpha = dot(w, cross(planar_hitpt_vector, v));
        auto beta = dot(w, cross(u, planar_hitpt_vector));

        if(!is_interior(alpha, beta, rec))
            return false;

        rec.t = t;
        rec.p = intersection;
        rec.mat = mat;
        rec.object_id = id;
        rec.set_face_normal(r, normal);

        return true;
    }

    virtual bool is_interior(double a, double b, hit_record& rec) const {
        interval unit_interval = interval(0, 1);

        if(!unit_interval.contains(a) || !unit_interval.contains(b))//if alpha / beta is not a unit vector, it means its outside the bounds of the quad
            return false;

        rec.u = a;//u is the x axis coordinate in the quad
        rec.v = b;//v is the y axis coordinate in the quad
        return true;
    }

    double pdf_value(const point3& origin, const vec3& direction) const override {
        hit_record rec;
        if (!this->hit(ray(origin, direction), interval(0.001, infinity), rec))
            return 0;

        auto distance_squared = rec.t * rec.t * direction.length_squared();
        auto cosine = std::fabs(dot(direction, rec.normal) / direction.length());

        return distance_squared / (cosine * area);
    }

    vec3 random(const point3& origin) const override {
        auto p = Q + (random_double() * u) + (random_double() * v);
        return p - origin;
    }

private:
    point3 Q;//point of the lower left vertex of the quadrilateral
    vec3 u, v; // u is vector (along with length) representing breath of the quadrilateral and v is the vector (along with length) representing length of the quadrilateral 
    shared_ptr<material> mat;
    aabb bbox;
    vec3 normal;
    double D;
    vec3 w;//used for clalculating hit()
    double area;

};


inline shared_ptr<hittable_list> box(const point3& a, const point3& b, shared_ptr<material> mat){//a and b are points of two opposite vertices
    //returns 3D box made up of Quads
    auto sides = make_shared<hittable_list>();

    auto min = point3(std::fmin(a.x(), b.x()), std::fmin(a.y(), b.y()), std::fmin(a.z(), b.z()));
    auto max = point3(std::fmax(a.x(), b.x()), std::fmax(a.y(), b.y()), std::fmax(a.z(), b.z()));

    auto dx = vec3(max.x() - min.x(), 0, 0);
    auto dy = vec3(0, max.y() - min.y(), 0);
    auto dz = vec3(0, 0, max.z() - min.z());

    sides->add(make_shared<quad>(point3(min.x(), min.y(), max.z()), dx, dy, mat));//front
    sides->add(make_shared<quad>(point3(max.x(), min.y(), max.z()), -dz, dy, mat));//right
    sides->add(make_shared<quad>(point3(max.x(), min.y(), min.z()), -dx, dy, mat));//back
    sides->add(make_shared<quad>(point3(min.x(), min.y(), min.z()), dz, dy, mat));//left
    sides->add(make_shared<quad>(point3(min.x(), max.y(), max.z()), dx, -dz, mat));//top
    sides->add(make_shared<quad>(point3(min.x(), min.y(), min.z()), dx, dz, mat));//bottom

    return sides;
}

#endif
