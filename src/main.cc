

#include "analysis/network_reach.h"
#include "analysis/scene_wide.h"
#include "core/rtweekend.h"
// #include "external/tiny_gltf/tiny_gltf_v3.h"
#include "optimize/bvh.h"
#include "core/camera.h"
#include "core/hittable.h"
#include "core/hittable_list.h"
#include "shape/sphere.h"
#include "appearance/material.h"
#include "appearance/texture.h"
#include "shape/quad.h"
#include "appearance/constant_medium.h"
#include "shape/tri.h"
#include "core/vec3.h"
#include <iostream>
#include <memory>
#include <string>
#include "reader/gltf2.h"
#include "analysis/visibility.h"
#include <fstream>


//PPM - R G B as values form 0 to 255 , \n at the end of a line, a group of 3 numbers make one pixel
void bouncing_spheres(hittable_list* world, camera* cam){

    // Za Warudo 
    // hittable_list world;//world of "ray" hittable objects
	
    auto checker = make_shared<checker_texture>(0.32,color(.2,.3,.1), color(.9,.9,.9));
    //auto ground_material = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    world->add(make_shared<sphere>(point3(0, -1000, 0), 1000, make_shared<lambertian>(checker)));

    for(int a = -11; a< 11; a++){
        for(int b = -11; b < 11; b++){
            auto choose_mat = random_double();
            point3 center(a +0.9*random_double(), 0.2, b+0.9*random_double());

            if((center - point3(4, 0.2, 0)).length() > 0.9) {
                shared_ptr<material> sphere_material;

                if(choose_mat < 0.8){
                    //diffuse
                    auto albedo = color::random() * color::random();
                    auto center2 = center + vec3(0, random_double(0,0.5), 0);
                    sphere_material = make_shared<lambertian>(albedo);
                    world->add(make_shared<sphere>(center, center2, 0.2, sphere_material));
                } else if(choose_mat < 0.95) {
                    //metal 
                    auto albedo = color::random(0.5, 1);
                    auto fuzz = random_double(0, 0.5);
                    sphere_material = make_shared<metal>(albedo, fuzz);
                    world->add(make_shared<sphere>(center, 0.2, sphere_material));
                } else {
                    //glass
                    sphere_material = make_shared<dielectric>(1.5);
                    world->add(make_shared<sphere>(center, 0.2, sphere_material));
                }
            }
        }
    }

    auto material1 = make_shared<dielectric>(1.5);
    world->add(make_shared<sphere>(point3(0,1,0),1.0,material1));

    auto material2 = make_shared<lambertian>(color(0.4, 0.2, 0.1));
    world->add(make_shared<sphere>(point3(-4, 1, 0), 1.0, material2));

    auto material3 = make_shared<metal>(color(0.7, 0.6, 0.5), 0.0);
    world->add(make_shared<sphere>(point3(4,1,0), 1.0, material3));

    // world = hittable_list(make_shared<bvh_node>(world));//converting the list of hittable objects to a tree of bounding boxes
    cam->aspect_ratio = 16.0 / 9.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;
    cam->vfov = 20;
    cam->lookfrom = point3(13,2,3);
    cam->lookat = point3(0,0,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0.70, 0.80, 1.00);

    cam->defocus_angle = 0.6;
    cam->focus_dist = 10.0;
}

void checkered_spheres(hittable_list* world, camera* cam) {

    auto checker = make_shared<checker_texture>(0.32, color(.2, .3, .1), color(.9, .9, .9));

    world->add(make_shared<sphere>(point3(0, -10, 0), 10, make_shared<lambertian>(checker)));
    world->add(make_shared<sphere>(point3(0, 10, 0), 10, make_shared<lambertian>(checker)));

    cam->aspect_ratio = 16.0 / 9.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;
    cam->vfov = 20;
    cam->lookfrom = point3(13,2,3);
    cam->lookat = point3(0,0,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0.70, 0.80, 1.00);

    cam->defocus_angle = 0;
}

void earth(hittable_list* world, camera* cam) {
    auto earth_texture = make_shared<image_texture>("earthmap.jpg");
    auto earth_surface = make_shared<lambertian>(earth_texture);
    auto globe = make_shared<sphere>(point3(0,0,0), 2, earth_surface);

    world->add(globe);

    cam->aspect_ratio = 16.0 / 9.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;
    cam->vfov = 20;
    cam->lookfrom = point3(0,0,12);
    cam->lookat = point3(0,0,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0.70, 0.80, 1.00);

    cam->defocus_angle = 0;

}

void perlin_spheres(hittable_list* world, camera* cam) {
    auto pertext = make_shared<noise_texture>(5);
    world->add(make_shared<sphere>(point3(0,-1000,0), 1000, make_shared<lambertian>(pertext)));
    world->add(make_shared<sphere>(point3(0,2,0), 2, make_shared<lambertian>(pertext)));

    cam->aspect_ratio = 16.0 / 9.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;
    cam->vfov = 20;
    cam->lookfrom = point3(13,2,3);
    cam->lookat = point3(0,0,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0.70, 0.80, 1.00);

    cam->defocus_angle = 0;
}

void quads(hittable_list* world, camera* cam) {
    //Materials
    auto left_red = make_shared<lambertian>(color(1.0, 0.2, 0.2));
    auto back_green = make_shared<lambertian>(color(0.2, 1.0, 0.2));
    auto right_blue = make_shared<lambertian>(color(0.2, 0.2, 1.0));
    auto upper_orange = make_shared<lambertian>(color(1.0, 0.5, 0.0));
    auto lower_teal = make_shared<lambertian>(color(0.2, 0.8, 0.8));

    //quads
    world->add(make_shared<quad>(point3(-3,-2,5), vec3(0,0,-4), vec3(0,4,0), left_red));
    world->add(make_shared<quad>(point3(-2,-2,0), vec3(4,0,0), vec3(0,4,0), back_green));
    world->add(make_shared<quad>(point3(3,-2,1), vec3(0,0,4), vec3(0,4,0), right_blue));
    world->add(make_shared<quad>(point3(-2,3,1), vec3(4,0,0), vec3(0,0,4), upper_orange));
    world->add(make_shared<quad>(point3(-2,-3,5), vec3(4,0,0), vec3(0,0,-4), lower_teal));

    cam->aspect_ratio = 1.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;

    cam->vfov = 80;
    cam->lookfrom = point3(0,0,9);
    cam->lookat = point3(0,0,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0.70, 0.80, 1.00);

    cam->defocus_angle = 0;

    // cam->render(world);

}

void simple_light(hittable_list* world, camera* cam) {
    auto pertext = make_shared<noise_texture>(4);
    world->add(make_shared<sphere>(point3(0, -1000, 0), 1000, make_shared<lambertian>(pertext)));
    world->add(make_shared<sphere>(point3(0, 2, 0), 2, make_shared<lambertian>(pertext)));

    auto difflight  = make_shared<diffuse_light>(color(4,4,4));
    world->add(make_shared<quad>(point3(3,1,-2), vec3(2,0,0), vec3(0,2,0), difflight));

    cam->aspect_ratio = 16.0 / 9.0;
    cam->image_width = 400;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;

    cam->vfov = 20;
    cam->lookfrom = point3(26,3,6);
    cam->lookat = point3(0,2,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0,0,0);

    cam->defocus_angle = 0;

}

void cornell_box(hittable_list* world, camera* cam) {
    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(15, 15, 15));

    world->add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555), green));
    world->add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555), red));
    world->add(make_shared<quad>(point3(343,554,332), vec3(-130,0,0), vec3(0,0,-105), light));
    world->add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555), white));
    world->add(make_shared<quad>(point3(555,555,555), vec3(-555,0,0), vec3(0,0,-555), white));
    world->add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0), white));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1,15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));
    world->add(box1);

    // shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    // box2 = make_shared<rotate_y>(box2,-18);
    // box2 = make_shared<translate>(box2, vec3(130,0,65));
    // world->add(box2);

    auto glass = make_shared<dielectric>(1.5);
    world->add(make_shared<sphere>(point3(190,90,190), 90, glass));


    cam->aspect_ratio = 1.0;
    cam->image_width = 600;
    cam->samples_per_pixel = 10;
    cam->max_depth = 50;

    cam->vfov = 40;
    cam->lookfrom = point3(278,278,-800);
    cam->lookat = point3(278,278,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0,0,0);

    cam->defocus_angle = 0;

}

void cornelle_smoke(hittable_list* world, camera* cam) {
    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(7, 7, 7));

    world->add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555),green ));
    world->add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555),red ));
    world->add(make_shared<quad>(point3(113,554,127), vec3(330,0,0), vec3(0,0,305),light ));
    world->add(make_shared<quad>(point3(0,555,0), vec3(555,0,0), vec3(0,0,555),white ));
    world->add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555),white ));
    world->add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0),white ));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1, 15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));

    shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    box2 = make_shared<rotate_y>(box2, -18);
    box2 = make_shared<translate>(box2, vec3(130,0,165));

    world->add(make_shared<constant_medium>(box1, 0.01, color(0,0,0)));
    world->add(make_shared<constant_medium>(box2, 0.01, color(1,1,1)));


    cam->aspect_ratio = 1.0;
    cam->image_width = 600;
    cam->samples_per_pixel = 5000;
    cam->max_depth = 50;

    cam->vfov = 40;
    cam->lookfrom = point3(278,278,-800);
    cam->lookat = point3(278,278,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0,0,0);

    cam->defocus_angle = 0;

}


void book2_final(hittable_list* world, camera* cam, int image_width, int samples_per_pixel, int max_depth) {
    hittable_list boxes1;
    auto ground = make_shared<lambertian>(color(0.48, 0.83, 0.53));

    int boxes_per_side = 20;

    for(int i = 0; i < boxes_per_side; i++) {
        for(int j = 0; j < boxes_per_side; j++) {
            auto w = 100.0;
            auto x0 = -1000.0 + i*w;
            auto z0 = -1000.0 + j*w;
            auto y0 = 0.0;
            auto x1 = x0 + w;
            auto y1 = random_double(1,101);
            auto z1 = z0 + w;

            boxes1.add(box(point3(x0,y0,z0), point3(x1,y1,z1), ground));
        }
    }

    world->add(make_shared<bvh_node>(boxes1));

    auto light = make_shared<diffuse_light>(color(7,7,7));
    world->add(make_shared<quad>(point3(123,554,147), vec3(300,0,0), vec3(0,0,265), light));

    auto center1 = point3(400,400,200);
    auto center2 = center1 + vec3(30,0,0);
    auto sphere_material = make_shared<lambertian>(color(0.7, 0.3, 0.1));
    world->add(make_shared<sphere>(center1, center2, 50, sphere_material));

    world->add(make_shared<sphere>(point3(260,250,45), 50, make_shared<dielectric>(1.5)));
    world->add(make_shared<sphere>(point3(0,150,145), 50, make_shared<metal>(color(0.8,0.8,0.9), 1.0)));

    auto boundary = make_shared<sphere>(point3(360,150,145), 70, make_shared<dielectric>(1.5));
    world->add(boundary);
    world->add(make_shared<constant_medium>(boundary,0.2, color(0.2,0.4,0.9)));
    boundary = make_shared<sphere>(point3(0,0,0), 5000, make_shared<dielectric>(1.5));
    world->add(make_shared<constant_medium>(boundary, 0.0001, color(1,1,1)));

    auto emat = make_shared<lambertian>(make_shared<image_texture>("earthmap.jpg"));
    world->add(make_shared<sphere>(point3(400,200,400), 100, emat));
    auto pertext = make_shared<noise_texture>(0.2);
    world->add(make_shared<sphere>(point3(220,280,300), 80, make_shared<lambertian>(pertext)));

    hittable_list boxes2;
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    int ns = 1000;
    for(int j = 0; j < ns; j++){
        boxes2.add(make_shared<sphere>(point3::random(0,165),10,white));
    }

    world->add(make_shared<translate>(make_shared<rotate_y>(make_shared<bvh_node>(boxes2), 15), vec3(-199, 270, 395)));

    cam->aspect_ratio = 1.0;
    cam->image_width = image_width;
    cam->samples_per_pixel = samples_per_pixel;
    cam->max_depth = max_depth;
    cam->background = color(0,0,0);

    cam->vfov = 40;
    cam->lookfrom = point3(478, 278, -600);
    cam->lookat = point3(278, 278, 0);
    cam->vup = vec3(0, 1, 0);
    cam->defocus_angle = 0;
}

void cornelle_smoke_multithreading(hittable_list* world, camera* cam) {
    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(7, 7, 7));

    world->add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555),green ));
    world->add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555),red ));
    world->add(make_shared<quad>(point3(113,554,127), vec3(330,0,0), vec3(0,0,305),light ));
    world->add(make_shared<quad>(point3(0,555,0), vec3(555,0,0), vec3(0,0,555),white ));
    world->add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555),white ));
    world->add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0),white ));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1, 15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));

    shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    box2 = make_shared<rotate_y>(box2, -18);
    box2 = make_shared<translate>(box2, vec3(130,0,165));

    world->add(make_shared<constant_medium>(box1, 0.01, color(0,0,0)));
    world->add(make_shared<constant_medium>(box2, 0.01, color(1,1,1)));


    cam->aspect_ratio = 1.0;
    cam->image_width = 600;
    cam->samples_per_pixel = 100;
    cam->max_depth = 50;

    cam->vfov = 40;
    cam->lookfrom = point3(278,278,-800);
    cam->lookat = point3(278,278,0);
    cam->vup = vec3(0,1,0);
    cam->background = color(0,0,0);

    cam->defocus_angle = 0;

}


int main(int argc, char* argv[]){

    bool gltf2 = false;
    bool gltf2cam = false;
    bool flash = false;
    bool g_analyze = false;

    bool reachability = false;
    bool scene_wide = false;

    bool sky_enabled = false;

    double g_illumination_threshold = 1.0;
    char* filename;
    camera cam;
    hittable_list world;
    int thread_count = 1;
    std::string analysis_out = "visibility_summary.md";
    std::string render_out = "out.ppm";

    if (argc <= 1) {
        std::cerr << "Not enough options\nUse " << argv[0] <<" --help for more info";
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        std::string_view arg = argv[i];

        if (arg == "--help") {
            std::cout
                << "Renders a scene into a ppm image. ppm image data is printed "
                "on to stdout, pipe into a file to save."
                << "\nUSAGE:\nraytrace [options] > output.ppm" << "\nOPTIONS:"
                << "\n  --sample [n]: load the nth sample scene, 1 <= n <= 10"
                << "\n                n = 1 : bouncing spheres"
                << "\n                    2 : checkered spheres"
                << "\n                    3 : earth"
                << "\n                    4 : perlin spheres"
                << "\n                    5 : quads"
                << "\n                    6 : simple light"
                << "\n                    7 : cornell box"
                << "\n                    8 : cornelle smoke"
                << "\n                    9 : book2 final"
                << "\n                    10 : cornelle smoke multithreading"
                << "\n"
                << "\n  --analyze [illumination-threshold] : enable illumination analysis with threshold"
                << "\n  --analysis-out [filepath.md] : path to the illumination analysis output"
                << "\n                                 prints it as a markdown."
                << "\n                                 if not used when --analyze, then defaults to ./visibility_summary.md"
                << "\n"
                << "\n  --render-out [filepath.ppm] : path to the render output (outputs in ppm format)"
                << "\n                            (default=./out.ppm)"
                << "\n"
                << "\n  --scene-wide [illumination-threshold] : run a full scene illumination threshold with the threshold"
                << "\n"
                << "\n  --reachability [signal-threshold] : check for reachability with given threshold"
                << "\n"
                << "\n  --enable-sky : use sky as a general light source when ray reaches nothing after max depth"
                << "\n"
                << "\n  --gltf2 [gltf/glb file path] : load a scene from a "
                "gltf/glb file"
                << "\n"
                << "\n  --gltf2cam : load camera from the gltf file"
                << "\n"
                << "\n  --cam [opt val] : set specific options for the camera"
                "\n        spp [int] - set the samples per pixel (default=10)"
                "\n        ar [float] - set the aspect ratio of the camera "
                "(width/length) (default=1.0)"
                "\n        width [int] - set the width (in pixels) of the "
                "camera (default=100)"
                "\n        bounces [int] - number of times a ray is allowed "
                "to bounce (reflect) off of surfaces (default=10)"
                "\n        lookfrom [float] [float] [float] - the 3d coordinates of "
                "where the camera should be (default=(0,0,0))"
                "\n        lookat [float] [float] [float] - the 3d coordinates of a "
                "point the camera should be pointed towards (default=(0,0,-1))"
                "\n        defocus [float] -  set defocus angle of the camera (default=0)"
                "\n        vfov [float] -  set fov of the camera (default=90)"
                "\n        vup [float] [float] [float] - vector pointing 'up' w.r.t. the camera (default=(0,1,0))"
                "\n        background [float] [float] [float] - rgb colors for background of the scene (default=(0,0,0))"
                "\n        example - set some example values for each camera "
                "attribute:"
                "\n                  ar=1.0, width=600, spp=10, bounces=50, vfov=40"
                "\n                  lookfrom=(8,7,5), lookat=(0,0,0), defocus=0"
                "\n                  vup=(0,1,0), background=(0,0,0)"
                << "\n"
                << "\n  --flashon : add a light emitting triangle right behind "
                "the camera"
                "\n              (to emulate a flash?)"
                << "\n"
                << "\n  --threads [n] : number of threads to use for rendering (default=1)"
                << "\n"
                << "\n  --help : print this message and exit"
                << "\n";

            return 0;
        }

        else if (arg == "--sample") {
            if (i + 1 >= argc) {
                std::cerr << "Sample number required, --help for more info";
                return 1;
            }
            int choice = std::stoi(argv[++i]);
            switch(choice) {
            case 1: bouncing_spheres(&world, &cam); break;
            case 2: checkered_spheres(&world, &cam); break;
            case 3: earth(&world, &cam); break;
            case 4: perlin_spheres(&world, &cam); break;
            case 5: quads(&world, &cam); break;
            case 6: simple_light(&world, &cam); break;
            case 7: cornell_box(&world, &cam); break;
            case 8:cornelle_smoke(&world, &cam); break;
            case 9: book2_final(&world, &cam, 800, 10000, 40); break;
            }
        }

        else if (arg == "--render-out") {
            if (i + 1 >= argc) {
                std::cerr << "render output file path required, --help for more info";
                return 1;
            }
            render_out = argv[++i];
        }

        else if (arg == "--analyze") {
            if (i + 1 >= argc) {
                std::cerr << "illumination threshold required, --help for more info";
                return 1;
            }
            g_analyze = true;
            g_illumination_threshold = std::stod(argv[++i]);
        }

        else if (arg == "--scene-wide") {
            if (i + 1 >= argc) {
                std::cerr << "illumination threshold required, --help for more info";
                return 1;
            }
            scene_wide = true;
            g_illumination_threshold = std::stod(argv[++i]);
        }

        else if (arg == "--analysis-out") {
            if (i + 1 >= argc) {
                std::cerr << "analysis output file path required, --help for more info";
                return 1;
            }
            analysis_out = argv[++i];
        }

        else if (arg == "--enable-sky") {
            sky_enabled = true;
        }

        else if (arg == "--reachability") {
            if (i + 1 >= argc) {
                std::cerr << "signal threshold required, --help for more info";
                return 1;
            }
            reachability = true;
            g_illumination_threshold = std::stod(argv[++i]);
        }

        // gltf2 file import opt
        else if (arg == "--gltf2") {
            if (i + 1 >= argc) {
                std::cerr << "Path to gltf/glb file required, --help for more info";
                return 1;
            }
            filename = argv[++i];
            gltf2 = true;
        }
        // import camera from gltf2 opt
        else if (arg == "--gltf2cam") {
            gltf2cam = true;
        }

        // camera opt (overrides imported cam)
        else if (arg == "--cam") {
            bool camopts = true;
            while (camopts && i+1 < argc) {
                std::string_view opt = argv[++i];

                if (opt == "example") {
                    cam.aspect_ratio = 1.0;
                    cam.image_width = 600;
                    cam.samples_per_pixel = 10;
                    cam.max_depth = 50;
                    cam.defocus_angle = 0;
                    cam.vfov = 40;
                    cam.lookfrom = point3(8,7,5);
                    cam.lookat = point3(0,0,0);
                    cam.vup = vec3(0,1,0);
                    cam.background = color(0,0,0);
                } else if (opt == "spp") {
                    cam.samples_per_pixel = std::stoi(argv[++i]);
                } else if (opt == "ar") {
                    cam.aspect_ratio = std::stof(argv[++i]);
                } else if (opt == "width") {
                    cam.image_width = std::stoi(argv[++i]);
                } else if (opt == "bounces") {
                    cam.max_depth = std::stoi(argv[++i]);
                } else if (opt == "lookfrom") {
                    float a = std::stof(argv[++i]);
                    float b = std::stof(argv[++i]);
                    float c = std::stof(argv[++i]);
                    cam.lookfrom = point3(a,b,c);
                } else if (opt == "lookat") {
                    float a = std::stof(argv[++i]);
                    float b = std::stof(argv[++i]);
                    float c = std::stof(argv[++i]);
                    cam.lookat = point3(a,b,c);
                } else if (opt == "defocus") {
                    cam.defocus_angle = std::stof(argv[++i]);
                } else if (opt == "vfov") {
                    cam.vfov = std::stof(argv[++i]);
                } else if (opt == "vup") {
                    float a = std::stof(argv[++i]);
                    float b = std::stof(argv[++i]);
                    float c = std::stof(argv[++i]);
                    cam.vup = point3(a,b,c);
                } else if (opt == "background") {
                    float a = std::stof(argv[++i]);
                    float b = std::stof(argv[++i]);
                    float c = std::stof(argv[++i]);
                    cam.background = color(a,b,c);
                } else {
                    i--;
                    camopts = false;
                }
            }
        }

        // add light behind camera opt
        else if (arg == "--flashon") {
            flash = true;
        }

        else if (arg == "--threads") {
            if (i + 1 >= argc) {
                std::cerr << "Number of threads to use required, --help for more info";
                return 1;
            }
            thread_count = std::atoi(argv[++i]);
        }

        else {
            std::cerr << "Invalid argument: " << argv[i] << "\nUse --help for more info";
            return -1;
        }
    }

    if (gltf2) {
        tg3_model* model = gltf2_open(filename);

        gltf2_import_into_world(
                                model,
                                &world
                               );

        if (gltf2cam) {
            gltf2_import_camera(*model, &cam);
        }

        gltf2_close(model);
    }

    if (flash) {
        add_light_behind_cam(&world, cam);
    }

    hittable_list render_world = hittable_list(make_shared<bvh_node>(world));
    render_world.lights = world.lights;

    if (reachability) {
      if (net_reach::host_reachable(render_world, cam.lookfrom,
                                    cam.samples_per_pixel, cam.max_depth,
                                    g_illumination_threshold
                                   )) {
          std::cout << "REACHABLE !!\n";
      } else {
          std::cout << "NOT REACHABLE\n";
      }

      return 0;
    }

    if (scene_wide) {
      auto stats = scene_wide::analyze_scene_wide(
          render_world, cam.samples_per_pixel, cam.max_depth,
          g_illumination_threshold);

        std::ofstream md(analysis_out);
        if (!md) { std::cerr << "ERROR: could not write " << analysis_out << "\n"; return -1; }
        print_visibility_summary_md(md, stats, false);

        return 0;
    }

    // render_or_analyze(cam, render_world, g_analyze, g_illumination_threshold, thread_count);
    if (g_analyze) {
        auto prims = collect_primitives(world);
        auto stats = cam.render_and_analyze(render_world, thread_count, prims, g_illumination_threshold, render_out, sky_enabled);
        std::ofstream md(analysis_out);
        if (!md) { std::cerr << "ERROR: could not write " << analysis_out << "\n"; return -1; }
        print_visibility_summary_md(md, stats);
    } else {
        cam.render(render_world, thread_count, render_out, sky_enabled);
    }

    return 0;
}
