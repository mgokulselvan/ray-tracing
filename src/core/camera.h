#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"
#include "../appearance/material.h"
#include "hittable_list.h"
#include "pdf.h"
#include <cstdio>
#include <fstream>
#include <thread>
#include <vector>
#include <functional>
#include <map>
#include <mutex>

class camera {
public:
    /*public camera params*/
    double aspect_ratio = 1.0; //ratio of image -width over height
    int image_width = 100; //randered image width in pixel count
    int samples_per_pixel = 10; //how many rays to send through each pixel into the world
    int max_depth = 10; //max number of ray bounce, which controls the number of recursions when the ray hits a surface
    double vfov = 90; //vertical view angle(field of view)
    point3 lookfrom = point3(0,0,0);//point from where we are looking from (this is generally the camera position)
    point3 lookat = point3(0,0,-1);//point at which we are looking at
    vec3 vup = vec3(0,1,0);//vector pointing towards what is considered as up for the camera

    double defocus_angle = 0; //we use this angle, and from this , we calculate the radius of the disk at the camera from where a point is randomly selected as origin of the light,this angle is the angle formed at the cone from the point where we are looking at , towards the camera,its a cone because here we are considering camera as a disk rather than one point, that is why , this angle is 0 when camera is just a point, if its more, then camera isnt a point, rather, its a disk, and we use this to get blur
    double focus_dist = 10;//how far the object is at where we want focus on, this is where the viewport lies (previously we used focal_length for this purpose, but since both have same values for our project we use replaced it)
    color background; //Scene's background color, the one that must be rendered if the ray didnt hit anything

    void render(const hittable_list& world, std::string filepath, bool sky_enabled = false) {
        initialize();
        //Rendering


        // TOO DOO FACTOR THIS OUT INTO A FUN
        ///////////////////////////////////////////////////////////////////////
        hittable_list lights;                                             //
        for (const auto &light : world.lights) {                          //
            lights.add(light);                                            //
        }                                                                 //
        std::cerr << lights.objects.size() << " Lights\n";                //
        //
        std::ofstream out(filepath);                                      //
        if (!out) {                                                       //
            std::cerr << "ERROR: could not write " << filepath << "\n";     //
            exit(-3);                                                       //
        }                                                                 //
        //
        out << "P3\n" << image_width << ' ' << image_height << "\n255\n"; //
        ///////////////////////////////////////////////////////////////////////
        /*
          P3  <--says its a ppm image
          256 256  <-- width and height (in pixels)
          255 <-- max intensity of RGB each
          *image starts here*
          */

        for(int j = 0; j < image_height; j++){
            std::clog << "\rScanlines remaining: " <<(image_height - j) <<  ' ' << std:: flush;
            for(int i  = 0;i < image_width;i++){
                color pixel_color(0,0,0);


                /* without stratification
                   for(int sample = 0; sample < samples_per_pixel; sample++) {
                   ray r = get_ray(i,j);
                   pixel_color+=ray_color(r,max_depth,world);
                   }
                */
                //stratification applied
                for(int s_j=0; s_j < sqrt_spp; s_j++){
                    for(int s_i=0; s_i < sqrt_spp; s_i++){
                        ray r = get_ray(i,j,s_i,s_j);
                        pixel_color+=ray_color(r, max_depth, world, lights, sky_enabled);
                    }
                }


                /*
                 * this is point sampling, which leads to aliasing, the jagged boundaries on our rendered images, in real life , this doesnt happen, because image is continues, and instead of harsh jaggies, we have smooth blend between foreground and background, we do this by sending multiples samples through a single pixel for all pixels on the image
                 auto pixel_center = pixel00_loc + (i*pixel_delta_u) + (j*pixel_delta_v);
                 auto ray_direction = pixel_center - center;//not unit vector, cuz we need the magnitude or something? later , in some function, i dont remember which, i have written so many , vectors are all over my brain 
                 ray r(center, ray_direction);

                 color pixel_color = ray_color(r,world);
                */
                write_color(out,pixel_samples_scale*pixel_color);
            }
        }
        out.close();
        std::clog << "\rDone.                                 \n";
    }

    //rendering parts for implementing multithreading
    void renderByParts(const hittable_list& world, const hittable& lights, int scanLineStart, int scanLineEnd, bool sky_enabled = false) {
        for(int j = scanLineStart; j < scanLineEnd; j++){
            std::clog << "\rScanlines remaining: " <<(scanlines) <<  ' ' << std:: flush;
            for(int i  = 0;i < image_width;i++){
                color pixel_color(0,0,0);

                for(int s_j=0; s_j < sqrt_spp; s_j++){
                    for(int s_i=0; s_i < sqrt_spp; s_i++){
                        ray r = get_ray(i,j,s_i,s_j);
                        pixel_color+=ray_color(r, max_depth, world, lights, sky_enabled);
                    }
                }

                pixels[j][i] = pixel_samples_scale*pixel_color;
            }
            scanlines--;
        }
    }

    void render(const hittable_list& world, int threads, std::string filepath, bool sky_enabled = false){
        initialize();

        hittable_list lights;
        for (const auto &light : world.lights) {
            lights.add(light);
        }
        std::cerr << lights.objects.size() << " Lights\n";

        scanlines = image_height;
        std::vector<std::thread> workers;
        int rows_per_thread = image_height/threads;
        for(int i=0;i<threads;i++){
            int start = i*rows_per_thread;
            int end = (i==threads-1)? image_height:(i+1)*rows_per_thread;
            //std::thread t(renderByParts, world, start, end );
            workers.emplace_back(&camera::renderByParts,this, std::ref(world), std::ref(lights), start, end, sky_enabled );
        }

        for(auto& worker : workers)
            worker.join();


        std::ofstream out(filepath);
        if (!out) {
            std::cerr << "ERROR: could not write " << filepath << "\n";
            exit(-3);
        }

        out << "P3\n" << image_width << ' ' << image_height << "\n255\n";
        for(auto row : pixels)
            for(auto pixel : row)
                write_color(out,pixel);

        out.close();
    }


    // NORMAL RENDERING ^^^^^^


    // VISIBILITY ANALYSIS vvvvv




    std::map<int, VisibilityStats>
    render_and_analyze(const hittable_list &world,
                       const std::vector<shared_ptr<hittable>> &primitives,
                       double illumination_threshold, std::string filepath,
                       bool sky_enabled = false
                      ){
        initialize();
        //Rendering

        // TOO DOO FACTOR THIS OUT INTO A FUN
        ///////////////////////////////////////////////////////////////////////
        if (samples_per_pixel < 1) samples_per_pixel = 1;                 //
        double saved_defocus = defocus_angle;                             //
        defocus_angle = 0;                                                //
        //
        std::map<int, VisibilityStats> stats;                             //
        for (auto& prim : primitives) {                                   //
            if (prim->id < 0) prim->id = next_object_id();                //
            auto& st = stats[prim->id];                                   //
            st.id = prim->id;                                             //
            st.total_area = prim->surface_area();                         //
        }                                                                 //
        //
        int spp_eff = sqrt_spp * sqrt_spp;                                //
        if (spp_eff < 1) spp_eff = 1;                                     //
        double pixel_area = cross(pixel_delta_u, pixel_delta_v).length(); //
        const double cos_floor = 0.01;                                    //
        ///////////////////////////////////////////////////////////////////////


        // TOO DOO FACTOR THIS OUT INTO A FUN
        ///////////////////////////////////////////////////////////////////////
        hittable_list lights;                                             //
        for (const auto &light : world.lights) {                          //
            lights.add(light);                                            //
        }                                                                 //
        std::cerr << lights.objects.size() << " Lights\n";                //
        //
        std::ofstream out(filepath);                                      //
        if (!out) {                                                       //
            std::cerr << "ERROR: could not write " << filepath << "\n";     //
            exit(-3);                                                       //
        }                                                                 //
        //
        out << "P3\n" << image_width << ' ' << image_height << "\n255\n"; //
        ///////////////////////////////////////////////////////////////////////

        for(int j = 0; j < image_height; j++){
            std::clog << "\rScanlines remaining: " <<(image_height - j) <<  ' ' << std:: flush;
            for(int i  = 0;i < image_width;i++){
                // TODO FACTOR THIS OUT TOO MAYBE?
                ////////////////////////////////////////////////////////////////////////////////////
                 color pixel_color(0,0,0);                                                      //
                                                                                                //
                 point3 pixel_center = pixel00_loc + (i * pixel_delta_u) + (j * pixel_delta_v); //
                 vec3 to_pixel = pixel_center - center;                                         //
                 double r_len = to_pixel.length();                                              //
                 double cos_off = dot(unit_vector(to_pixel), -w);                               //
                 double omega_sub = (r_len > 0 && cos_off > 0)                                  //
                     ? pixel_area * cos_off / (r_len * r_len) / spp_eff : 0.0;                  //
                ////////////////////////////////////////////////////////////////////////////////////

                //stratification applied
                for(int s_j=0; s_j < sqrt_spp; s_j++){
                    for(int s_i=0; s_i < sqrt_spp; s_i++){
                        ray r = get_ray(i,j,s_i,s_j, 0.0);
                        pixel_color += ray_color_with_analyze(
                                                              r, max_depth, world, lights, omega_sub, cos_floor,
                                                              &stats, illumination_threshold, sky_enabled
                                                             );
                    }
                }

                write_color(out,pixel_samples_scale*pixel_color);
            }
        }

        out.close();

        std::clog << "\rDone.                                 \n";

        defocus_angle = saved_defocus;
        return stats;
    }

    void renderByPartsAndAnalyze(const hittable_list &world,
                                 const hittable &lights, int scanLineStart,
                                 int scanLineEnd, int spp_eff,
                                 double pixel_area,
                                 std::map<int, VisibilityStats> *stats,
                                 double cos_floor,
                                 double illumination_threshold,
                                 bool sky_enabled
                                ) {
        for(int j = scanLineStart; j < scanLineEnd; j++){
            std::clog << "\rScanlines remaining: " <<(scanlines) <<  ' ' << std:: flush;
            for(int i  = 0;i < image_width;i++){
                // TODO FACTOR THIS OUT TOO MAYBE?
                ////////////////////////////////////////////////////////////////////////////////////
                 color pixel_color(0,0,0);                                                      //
                                                                                                //
                 point3 pixel_center = pixel00_loc + (i * pixel_delta_u) + (j * pixel_delta_v); //
                 vec3 to_pixel = pixel_center - center;                                         //
                 double r_len = to_pixel.length();                                              //
                 double cos_off = dot(unit_vector(to_pixel), -w);                               //
                 double omega_sub = (r_len > 0 && cos_off > 0)                                  //
                     ? pixel_area * cos_off / (r_len * r_len) / spp_eff : 0.0;                  //
                ////////////////////////////////////////////////////////////////////////////////////

                for(int s_j=0; s_j < sqrt_spp; s_j++){
                    for(int s_i=0; s_i < sqrt_spp; s_i++){
                        ray r = get_ray(i,j,s_i,s_j, 0.0);
                        pixel_color += ray_color_with_analyze(
                                                              r, max_depth, world, lights, omega_sub, cos_floor,
                                                              stats, illumination_threshold, sky_enabled
                                                             );
                    }
                }

                pixels[j][i] = pixel_samples_scale*pixel_color;
            }
            scanlines--;
        }
    }

    std::map<int, VisibilityStats>
    render_and_analyze(const hittable_list &world, int threads,
                       const std::vector<shared_ptr<hittable>> &primitives,
                       double illumination_threshold,
                       std::string filepath, bool sky_enabled = false
                      ){

        initialize();


        // TOO DOO FACTOR THIS OUT INTO A FUN
        ///////////////////////////////////////////////////////////////////////
        if (samples_per_pixel < 1) samples_per_pixel = 1;                 //
        double saved_defocus = defocus_angle;                             //
        defocus_angle = 0;                                                //
        //
        std::map<int, VisibilityStats> stats;                             //
        for (auto& prim : primitives) {                                   //
            if (prim->id < 0) prim->id = next_object_id();                //
            auto& st = stats[prim->id];                                   //
            st.id = prim->id;                                             //
            st.total_area = prim->surface_area();                         //
        }                                                                 //
        //
        int spp_eff = sqrt_spp * sqrt_spp;                                //
        if (spp_eff < 1) spp_eff = 1;                                     //
        double pixel_area = cross(pixel_delta_u, pixel_delta_v).length(); //
        const double cos_floor = 0.01;                                    //
        ///////////////////////////////////////////////////////////////////////


        hittable_list lights;
        for (const auto &light : world.lights) {
            lights.add(light);
        }
        std::cerr << lights.objects.size() << " Lights\n";

        scanlines = image_height;
        std::vector<std::thread> workers;
        int rows_per_thread = image_height/threads;
        for(int i=0;i<threads;i++){
            int start = i*rows_per_thread;
            int end = (i==threads-1)? image_height:(i+1)*rows_per_thread;
            //std::thread t(renderByParts, world, start, end );
            workers.emplace_back(&camera::renderByPartsAndAnalyze, this,
                                 std::ref(world), std::ref(lights), start, end,
                                 spp_eff, pixel_area, &stats, cos_floor, illumination_threshold, sky_enabled);
        }

        for(auto& worker : workers)
            worker.join();


        std::ofstream out(filepath);
        if (!out) {
            std::cerr << "ERROR: could not write " << filepath << "\n";
            exit(-3);
        }

        out << "P3\n" << image_width << ' ' << image_height << "\n255\n";
        for(auto row : pixels)
            for(auto pixel : row)
                write_color(out,pixel);

        out.close();

        defocus_angle = saved_defocus;
        return stats;
    }


private:
    /* private cam param*/
    int image_height; //calculated using image_width and aspect_ratio
    point3 center; //camera center
    point3 pixel00_loc; //location of pixel 0,0
    vec3 pixel_delta_u; //distance from one pixel center to another sidewise (to the right)
    vec3 pixel_delta_v; //distance from one pixel center to another vertically (below)
    double pixel_samples_scale; //color scale factor for a sum of pixel samples
    vec3 u, v, w;//u is vector pointing to the  right of the camera, w is vector pointing back direction of the camera from the point we are looking at, v is vector pointing to the up of the camera
    vec3 defocus_disk_u;
    vec3 defocus_disk_v;
    //stratification
    int sqrt_spp; //square root of number of samples per pixel
    double recip_sqrt_spp; // 1/sqrt_spp

    //my code for multithreading
    std::vector<std::vector<color>> pixels;
    int scanlines;
    mutable std::mutex stats_mutex; //guards the shared stats map in threaded analyze

    void initialize() {

        //Calculate the image height, and ensure that it's at least 1
        image_height = int(image_width / aspect_ratio);
        image_height = (image_height < 1) ? 1 : image_height;

        pixel_samples_scale = 1.0 / samples_per_pixel;

        //auto focal_length = (lookfrom - lookat).length();
        auto theta = degrees_to_radians(vfov);//converting degrees to radians cuz tan function needs radians
        auto h = std::tan(theta/2);//we need this for calculating height
        auto viewport_height = 2 * h * focus_dist; //focal_length;//we know the angle, tan of that angle, base length, to get the perpendicular length, we do tan(angle)*base_length(which is focal length) , we multiply this by 2 as a whole, because this only gives half the viewport height , above the camera, for below the camera, we need to add that once more, hence the multiplication by 2
        auto viewport_width = viewport_height * (double(image_width)/image_height);//using image width and height to calculate view port width instead of aspect ratio, because aspect ratio of image is not exact, due to type casting and checking if its <1

        sqrt_spp = int(std::sqrt(samples_per_pixel));
        pixel_samples_scale = 1.0 / (sqrt_spp * sqrt_spp);
        recip_sqrt_spp = 1.0 / sqrt_spp;


        center = lookfrom;//x -> leftRight , y-> upDown, z->direction of viewing
        w = unit_vector(lookfrom - lookat);
        u =  unit_vector(cross(vup, w));
        v = cross(w, u);//cross product produces vector perpendicular to both, its used to make both u and v vector, if you interchange the order, they produce opposite vectors

        //calculate vectors across the horizontal and down the vertical viewport edges.
        auto viewport_u = viewport_width * u;
        auto viewport_v = viewport_height * -v;

        //calculate the horizontal and vertical delta vectors from pixel to pixel.
        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        //calculate location of upper left corner of immage with using center as reference(as we have calculated it according to our camera position)
        auto viewport_upper_left = center - (focus_dist * w) - viewport_u/2 - viewport_v/2;

        //calculate location of the upper left pixel which is the first pixel of image and hence also of that to be rendered
        pixel00_loc = viewport_upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);

        auto defocus_radius = focus_dist * std::tan(degrees_to_radians(defocus_angle/2));
        // right of radius is just whatever was right with
        // respect to camera * radius of the circle(disk)
        defocus_disk_u = u * defocus_radius;
        // up of radius is just whatever was up with respect
        // to camera * radius of the circle(disk)
        defocus_disk_v = v * defocus_radius;

        //my code for multithreading
        pixels.resize(image_height);
        for(auto& row : pixels)
            row.resize(image_width);
    }

    ray get_ray(int i, int j, int s_i, int s_j, double fixed_time = -1) const {
        //sampled around the pixel location i, j for stratified sample square s_i, s_j
        //this stratification leads to better overall image
        auto offset = sample_square_stratified(s_i, s_j);
        // previously since we only took middle of each pixel,
        // we were doing pixel_loc +(i*pixel_delta_u) + (j*pixel_delta_v),
        // now we are adding offset to that i and j, wihch can only be
        // between -0.5 and 0.5, and hence it means, it will stay within the pixel
        auto pixel_sample = pixel00_loc +
            ((i + offset.x()) * pixel_delta_u) +
            ((j + offset.y()) * pixel_delta_v);

        //if defocus angle was 0, it means aperture is just one point, camera is only at one point
        auto ray_origin = (defocus_angle <=0)? center:defocus_disk_sample();

        //if it isnt 0, shoot a ray from any random point on the disk to the "look_at" position
        auto ray_direction = pixel_sample - ray_origin;
        // time goes from 0 to 1, instead of sending all rays to one
        // particular time, we send it to different times, and take
        // an average of that, this makes it blurry (we used this for
        // antialiasing, but now , its so that we simulate camera
        // shutter being open for some time while the objects move in the world)
        auto ray_time = (fixed_time >= 0) ? fixed_time : random_double();

        //we send another ray into the world in the same time stamp 
        return ray(ray_origin, ray_direction, ray_time);
    }

    //returns offset between -0.5 to 0.5 for each dimension
    vec3 sample_square() const {
        //Returns the vector to a random point in the [-0.5,-0.5] - [0.5,0.5] unit square
        return vec3(random_double() - 0.5, random_double() - 0.5, 0);
    }

    // returns vector to a random point in the square sub-pixel
    // specified by grid indices s_i and s_j, for ideal unit square pixel 
    vec3 sample_square_stratified(int s_i, int s_j) const {
        auto px = ((s_i + random_double()) * recip_sqrt_spp) - 0.5;
        auto py = ((s_j + random_double()) * recip_sqrt_spp) - 0.5;
        return vec3(px, py, 0);
    }

    point3 defocus_disk_sample() const {
        //return random point in the defocus disk
        auto p = random_in_unit_disk();
        return center + (p[0] * defocus_disk_u) + (p[1] * defocus_disk_v);
    }



    bool lights_list_empty(const hittable& lights) const {
        auto* list = dynamic_cast<const hittable_list*>(&lights);
        return list && list->objects.empty();
    }

    color ray_color_with_analyze(const ray &r, int depth,
                                 const hittable_list &world,
                                 const hittable &lights, double omega_sub,
                                 double cos_floor,
                                 std::map<int, VisibilityStats> *stats,
                                 double illumination_threshold,
                                 bool sky_enabled = false
                                ) const {//ray r has the info of what time it is travelling in

        // if ray has bounced the max limit and still hasnt hit anything,
        // we just consider it as black, pretty sure after these many
        // bounces, all the energy has been absorbed by something anyway
      if (depth <= 0){
              if (sky_enabled) {
                  vec3 unit_direction = unit_vector(r.direction());
                  auto a=0.5*(unit_direction.y()+1.0);
                  return (1.0-a)*color(1.0,1.0,1.0) + a*color(0.5,0.7,1.0);
              }

              return color(0,0,0);
      }

        hit_record rec;

        if(!world.hit(r, interval(0.001, infinity), rec))
            // using 0.001 instead of 0 , because a random generated
            // scattered ray might not start flush from the surface
            // of sphere, and might be a bit below or above the
            // sphere surface(this happens because of floating point
            // rounding errors , so its not accurately flush), if
            // its below, then it immediately hits the
            //  sphere again, to avoid this , we are giving some min
            //  value of t that the t has to be greater than,
            // why we avoid this? , because it keeps hitting within
            // the sphere, and then the outside of the sphere from
            // where this supposed ray inside sphere was a
            // scattering from , gets a dark color, a black spot,
            // as it keeps hitting within the walls of the sphere, this is knows as shadow acne
            return background;

        ray scattered;
        color attenuation;
        double pdf_value;
        scatter_record srec;
        color color_from_emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

        color final(0,0,0);


        int hit_id = rec.object_id;
        double d = (rec.p - center).length();
        double cos_theta = std::fabs(dot(-unit_vector(r.direction()), unit_vector(rec.normal)));
        double projected = d * d * omega_sub;
        double surface = projected / std::max(cos_theta, cos_floor);

        {
            std::lock_guard<std::mutex> lock(stats_mutex);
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
            
            // base class of material has false as default return
            // for this "scatter" function and light materials dont
            // have a scatter function,
            // so they return false by default
            final = color_from_emission;
        }

        else if (srec.skip_pdf) {
            final = srec.attenuation * ray_color(srec.skip_pdf_ray, depth-1, world, lights);
        } else {
            // pdf for sampling a random light source, mixed with random scatter;
            // with no lights registered, fall back to the material pdf alone
            shared_ptr<pdf> sampling_pdf;
            if (lights_list_empty(lights)) {
                sampling_pdf = srec.pdf_ptr;
            } else {
                auto light_ptr = make_shared<hittable_pdf>(lights, rec.p);
                sampling_pdf = make_shared<mixture_pdf>(light_ptr, srec.pdf_ptr);
            }

            scattered = ray(rec.p, sampling_pdf->generate(), r.time());
            pdf_value = sampling_pdf->value(scattered.direction());

            double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);

            color sample_color = ray_color(scattered, depth-1, world, lights);
            color color_from_scatter =
                (srec.attenuation * scattering_pdf * sample_color) / pdf_value;

            final =  color_from_emission + color_from_scatter;
        }


        double lum = final.x() + final.y() + final.z();
        if (lum >= illumination_threshold) {
            std::lock_guard<std::mutex> lock(stats_mutex);
            (*stats)[hit_id].lit_visible_area += surface;
        }

        return final;

        //code never reaches here now//
        //was used to send a gradient simulating sky whenever ray didnt hit anything
        // vec3 unit_direction = unit_vector(r.direction());
        // auto a=0.5*(unit_direction.y()+1.0);
        // return (1.0-a)*color(1.0,1.0,1.0) + a*color(0.5,0.7,1.0);
    }


    color ray_color(const ray& r,int depth, const hittable_list& world, const hittable& lights, bool sky_enabled = false) const {//ray r has the info of what time it is travelling in
        // if ray has bounced the max limit and still hasnt hit anything,
        // we just consider it as black, pretty sure after these many
        // bounces, all the energy has been absorbed by something anyway
      if (depth <= 0){
              if (sky_enabled) {
                  vec3 unit_direction = unit_vector(r.direction());
                  auto a=0.5*(unit_direction.y()+1.0);
                  return (1.0-a)*color(1.0,1.0,1.0) + a*color(0.5,0.7,1.0);
              }

              return color(0,0,0);
      }

      hit_record rec;

        if(!world.hit(r, interval(0.001, infinity), rec))
            // using 0.001 instead of 0 , because a random generated
            // scattered ray might not start flush from the surface
            // of sphere, and might be a bit below or above the
            // sphere surface(this happens because of floating point
            // rounding errors , so its not accurately flush), if
            // its below, then it immediately hits the
            //  sphere again, to avoid this , we are giving some min
            //  value of t that the t has to be greater than,
            // why we avoid this? , because it keeps hitting within
            // the sphere, and then the outside of the sphere from
            // where this supposed ray inside sphere was a
            // scattering from , gets a dark color, a black spot,
            // as it keeps hitting within the walls of the sphere, this is knows as shadow acne
            return background;

        ray scattered;
        color attenuation;
        double pdf_value;
        scatter_record srec;
        color color_from_emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);


        if (!rec.mat->scatter(r, rec, srec))
            // base class of material has false as default return
            // for this "scatter" function and light materials dont
            // have a scatter function,
            // so they return false by default
            return color_from_emission;

        if (srec.skip_pdf) {
            return srec.attenuation * ray_color(srec.skip_pdf_ray, depth-1, world, lights);
        }

        // pdf for sampling a random light source, mixed with random scatter;
        // with no lights registered, fall back to the material pdf alone
        shared_ptr<pdf> sampling_pdf;
        if (lights_list_empty(lights)) {
            sampling_pdf = srec.pdf_ptr;
        } else {
            auto light_ptr = make_shared<hittable_pdf>(lights, rec.p);
            sampling_pdf = make_shared<mixture_pdf>(light_ptr, srec.pdf_ptr);
        }

        scattered = ray(rec.p, sampling_pdf->generate(), r.time());
        pdf_value = sampling_pdf->value(scattered.direction());

        double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);

        color sample_color = ray_color(scattered, depth-1, world, lights);
        color color_from_scatter =
            (srec.attenuation * scattering_pdf * sample_color) / pdf_value;

        return color_from_emission + color_from_scatter;


        //code never reaches here now//
        // was used to send a gradient simulating sky whenever ray didnt hit anything
        vec3 unit_direction = unit_vector(r.direction());
        auto a=0.5*(unit_direction.y()+1.0);
        return (1.0-a)*color(1.0,1.0,1.0) + a*color(0.5,0.7,1.0);
    }
};


#include "../shape/tri.h"
inline void add_light_behind_cam(hittable_list *world, const camera& cam) {

    vec3 forward = unit_vector(cam.lookat - cam.lookfrom);
    vec3 right = unit_vector(cross(forward, cam.vup));
    vec3 up = unit_vector(cross(right, forward));

    point3 center = cam.lookfrom - 2.0 * forward;

    double size = 5.0;

    point3 a = center - size * right - size * up;
    point3 b = center + size * right - size * up;
    point3 c = center + size * up;

    auto light = make_shared<diffuse_light>(color(1, 1, 1));

    world->add(make_shared<tri>(a, b, c, light));
}

#endif
