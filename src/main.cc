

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
#include <memory>
#include <string>
#include "reader/gltf2.h"

//PPM - R G B as values form 0 to 255 , \n at the end of a line, a group of 3 numbers make one pixel
void bouncing_spheres(){

    // Za Warudo 
    hittable_list world;//world of "ray" hittable objects
	
    auto checker = make_shared<checker_texture>(0.32,color(.2,.3,.1), color(.9,.9,.9));
    //auto ground_material = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    world.add(make_shared<sphere>(point3(0, -1000, 0), 1000, make_shared<lambertian>(checker)));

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
                    world.add(make_shared<sphere>(center, center2, 0.2, sphere_material));
                } else if(choose_mat < 0.95) {
                    //metal 
                    auto albedo = color::random(0.5, 1);
                    auto fuzz = random_double(0, 0.5);
                    sphere_material = make_shared<metal>(albedo, fuzz);
                    world.add(make_shared<sphere>(center, 0.2, sphere_material));
                } else {
                    //glass
                    sphere_material = make_shared<dielectric>(1.5);
                    world.add(make_shared<sphere>(center, 0.2, sphere_material));
                }
            }
        }
    }

    auto material1 = make_shared<dielectric>(1.5);
    world.add(make_shared<sphere>(point3(0,1,0),1.0,material1));

    auto material2 = make_shared<lambertian>(color(0.4, 0.2, 0.1));
    world.add(make_shared<sphere>(point3(-4, 1, 0), 1.0, material2));

    auto material3 = make_shared<metal>(color(0.7, 0.6, 0.5), 0.0);
    world.add(make_shared<sphere>(point3(4,1,0), 1.0, material3));

    world = hittable_list(make_shared<bvh_node>(world));//converting the list of hittable objects to a tree of bounding boxes
    camera cam;

    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.vfov = 20;
    cam.lookfrom = point3(13,2,3);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0.70, 0.80, 1.00);

    cam.defocus_angle = 0.6;
    cam.focus_dist = 10.0;

    cam.render(world);
}

void checkered_spheres() {
    hittable_list world;

    auto checker = make_shared<checker_texture>(0.32, color(.2, .3, .1), color(.9, .9, .9));

    world.add(make_shared<sphere>(point3(0, -10, 0), 10, make_shared<lambertian>(checker)));
    world.add(make_shared<sphere>(point3(0, 10, 0), 10, make_shared<lambertian>(checker)));

    camera cam;
    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.vfov = 20;
    cam.lookfrom = point3(13,2,3);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0.70, 0.80, 1.00);

    cam.defocus_angle = 0;

    cam.render(world);
}

void earth() {
    auto earth_texture = make_shared<image_texture>("earthmap.jpg");
    auto earth_surface = make_shared<lambertian>(earth_texture);
    auto globe = make_shared<sphere>(point3(0,0,0), 2, earth_surface);

    camera cam;

    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.vfov = 20;
    cam.lookfrom = point3(0,0,12);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0.70, 0.80, 1.00);

    cam.defocus_angle = 0;

    cam.render(hittable_list(globe));//instanciating a hittable list only with one object (one of the constructors in hittable_list)
}

void perlin_spheres() {
    hittable_list world;
    auto pertext = make_shared<noise_texture>(5);
    world.add(make_shared<sphere>(point3(0,-1000,0), 1000, make_shared<lambertian>(pertext)));
    world.add(make_shared<sphere>(point3(0,2,0), 2, make_shared<lambertian>(pertext)));

    camera cam;

    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.vfov = 20;
    cam.lookfrom = point3(13,2,3);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0.70, 0.80, 1.00);

    cam.defocus_angle = 0;

    cam.render(world);
}

void quads() {
    hittable_list world;

    //Materials
    auto left_red = make_shared<lambertian>(color(1.0, 0.2, 0.2));
    auto back_green = make_shared<lambertian>(color(0.2, 1.0, 0.2));
    auto right_blue = make_shared<lambertian>(color(0.2, 0.2, 1.0));
    auto upper_orange = make_shared<lambertian>(color(1.0, 0.5, 0.0));
    auto lower_teal = make_shared<lambertian>(color(0.2, 0.8, 0.8));

    //quads
    world.add(make_shared<quad>(point3(-3,-2,5), vec3(0,0,-4), vec3(0,4,0), left_red));
    world.add(make_shared<quad>(point3(-2,-2,0), vec3(4,0,0), vec3(0,4,0), back_green));
    world.add(make_shared<quad>(point3(3,-2,1), vec3(0,0,4), vec3(0,4,0), right_blue));
    world.add(make_shared<quad>(point3(-2,3,1), vec3(4,0,0), vec3(0,0,4), upper_orange));
    world.add(make_shared<quad>(point3(-2,-3,5), vec3(4,0,0), vec3(0,0,-4), lower_teal));

    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;

    cam.vfov = 80;
    cam.lookfrom = point3(0,0,9);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0.70, 0.80, 1.00);

    cam.defocus_angle = 0;

    cam.render(world);

}

void simple_light() {
    hittable_list world;

    auto pertext = make_shared<noise_texture>(4);
    world.add(make_shared<sphere>(point3(0, -1000, 0), 1000, make_shared<lambertian>(pertext)));
    world.add(make_shared<sphere>(point3(0, 2, 0), 2, make_shared<lambertian>(pertext)));

    auto difflight  = make_shared<diffuse_light>(color(4,4,4));
    world.add(make_shared<quad>(point3(3,1,-2), vec3(2,0,0), vec3(0,2,0), difflight));

    camera cam;

    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 400;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;

    cam.vfov = 20;
    cam.lookfrom = point3(26,3,6);
    cam.lookat = point3(0,2,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    cam.defocus_angle = 0;

    cam.render(world);

}

void cornell_box() {
    hittable_list world;

    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(15, 15, 15));

    world.add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555), green));
    world.add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555), red));
    world.add(make_shared<quad>(point3(343,554,332), vec3(-130,0,0), vec3(0,0,-105), light));
    world.add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555), white));
    world.add(make_shared<quad>(point3(555,555,555), vec3(-555,0,0), vec3(0,0,-555), white));
    world.add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0), white));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1,15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));
    world.add(box1);

    // shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    // box2 = make_shared<rotate_y>(box2,-18);
    // box2 = make_shared<translate>(box2, vec3(130,0,65));
    // world.add(box2);

    auto glass = make_shared<dielectric>(1.5);
    world.add(make_shared<sphere>(point3(190,90,190), 90, glass));


    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 10;
    cam.max_depth = 50;

    cam.vfov = 40;
    cam.lookfrom = point3(278,278,-800);
    cam.lookat = point3(278,278,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    cam.defocus_angle = 0;


    cam.render(world);
}

void cornelle_smoke() {
    hittable_list world;

    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(7, 7, 7));

    world.add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555),green ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555),red ));
    world.add(make_shared<quad>(point3(113,554,127), vec3(330,0,0), vec3(0,0,305),light ));
    world.add(make_shared<quad>(point3(0,555,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0),white ));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1, 15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));

    shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    box2 = make_shared<rotate_y>(box2, -18);
    box2 = make_shared<translate>(box2, vec3(130,0,165));

    world.add(make_shared<constant_medium>(box1, 0.01, color(0,0,0)));
    world.add(make_shared<constant_medium>(box2, 0.01, color(1,1,1)));


    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 5000;
    cam.max_depth = 50;

    cam.vfov = 40;
    cam.lookfrom = point3(278,278,-800);
    cam.lookat = point3(278,278,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    cam.defocus_angle = 0;

    cam.render(world);
}


void book2_final(int image_width, int samples_per_pixel, int max_depth) {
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

    hittable_list world;

    world.add(make_shared<bvh_node>(boxes1));

    auto light = make_shared<diffuse_light>(color(7,7,7));
    world.add(make_shared<quad>(point3(123,554,147), vec3(300,0,0), vec3(0,0,265), light));

    auto center1 = point3(400,400,200);
    auto center2 = center1 + vec3(30,0,0);
    auto sphere_material = make_shared<lambertian>(color(0.7, 0.3, 0.1));
    world.add(make_shared<sphere>(center1, center2, 50, sphere_material));

    world.add(make_shared<sphere>(point3(260,250,45), 50, make_shared<dielectric>(1.5)));
    world.add(make_shared<sphere>(point3(0,150,145), 50, make_shared<metal>(color(0.8,0.8,0.9), 1.0)));

    auto boundary = make_shared<sphere>(point3(360,150,145), 70, make_shared<dielectric>(1.5));
    world.add(boundary);
    world.add(make_shared<constant_medium>(boundary,0.2, color(0.2,0.4,0.9)));
    boundary = make_shared<sphere>(point3(0,0,0), 5000, make_shared<dielectric>(1.5));
    world.add(make_shared<constant_medium>(boundary, 0.0001, color(1,1,1)));

    auto emat = make_shared<lambertian>(make_shared<image_texture>("earthmap.jpg"));
    world.add(make_shared<sphere>(point3(400,200,400), 100, emat));
    auto pertext = make_shared<noise_texture>(0.2);
    world.add(make_shared<sphere>(point3(220,280,300), 80, make_shared<lambertian>(pertext)));

    hittable_list boxes2;
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    int ns = 1000;
    for(int j = 0; j < ns; j++){
        boxes2.add(make_shared<sphere>(point3::random(0,165),10,white));
    }

    world.add(make_shared<translate>(make_shared<rotate_y>(make_shared<bvh_node>(boxes2), 15), vec3(-199, 270, 395)));

    camera cam;
    cam.aspect_ratio = 1.0;
    cam.image_width = image_width;
    cam.samples_per_pixel = samples_per_pixel;
    cam.max_depth = max_depth;
    cam.background = color(0,0,0);

    cam.vfov = 40;
    cam.lookfrom = point3(478, 278, -600);
    cam.lookat = point3(278, 278, 0);
    cam.vup = vec3(0, 1, 0);
    cam.defocus_angle = 0;
    cam.render(world);
}

void cornelle_smoke_multithreading() {
    hittable_list world;

    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(7, 7, 7));

    world.add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555),green ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555),red ));
    world.add(make_shared<quad>(point3(113,554,127), vec3(330,0,0), vec3(0,0,305),light ));
    world.add(make_shared<quad>(point3(0,555,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0),white ));

    shared_ptr<hittable> box1 = box(point3(0,0,0), point3(165,330,165), white);
    box1 = make_shared<rotate_y>(box1, 15);
    box1 = make_shared<translate>(box1, vec3(265, 0, 295));

    shared_ptr<hittable> box2 = box(point3(0,0,0), point3(165,165,165), white);
    box2 = make_shared<rotate_y>(box2, -18);
    box2 = make_shared<translate>(box2, vec3(130,0,165));

    world.add(make_shared<constant_medium>(box1, 0.01, color(0,0,0)));
    world.add(make_shared<constant_medium>(box2, 0.01, color(1,1,1)));


    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;

    cam.vfov = 40;
    cam.lookfrom = point3(278,278,-800);
    cam.lookat = point3(278,278,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    cam.defocus_angle = 0;

    cam.render(world,4);
}

void traingle_test_one() {
    hittable_list world;

    auto red = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto light = make_shared<diffuse_light>(color(7, 7, 7));

    world.add(make_shared<quad>(point3(555,0,0), vec3(0,555,0), vec3(0,0,555),green ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(0,555,0), vec3(0,0,555),red ));
    world.add(make_shared<quad>(point3(113,554,127), vec3(330,0,0), vec3(0,0,305),light ));
    world.add(make_shared<quad>(point3(0,555,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,0), vec3(555,0,0), vec3(0,0,555),white ));
    world.add(make_shared<quad>(point3(0,0,555), vec3(555,0,0), vec3(0,555,0),white ));

    // Pyramid vertices
    point3 A(180, 0, 180);
    point3 B(380, 0, 180);
    point3 C(380, 0, 380);
    point3 D(180, 0, 380);

    point3 Apex(280, 200, 280);

    // Base (2 triangles)
    world.add(make_shared<tri>(A, B, C, red));
    world.add(make_shared<tri>(A, C, D, red));

    world.add(make_shared<tri>(A, B, Apex, red));
    world.add(make_shared<tri>(B, C, Apex, green));
    world.add(make_shared<tri>(C, D, Apex, white));
    world.add(make_shared<tri>(D, A, Apex, red));

    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 10;
    cam.max_depth = 50;

    cam.vfov = 40;
    cam.lookfrom = point3(278,278,-800);
    cam.lookat = point3(278,278,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    cam.defocus_angle = 0;

    cam.render(world,4);
}

void gltf2_test() {
    hittable_list world;

    auto red = make_shared<diffuse_light>(color(5, 0, 0));

    tg3_model* model = gltf2_open("./gltf2s/testone.gltf");

    gltf2_import_into_world(
                            model,
                            &world
                           );

    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 10;
    cam.max_depth = 50;
    cam.background = color(0,0,0);
    cam.defocus_angle = 0;

    gltf2_import_camera(*model, &cam);

    gltf2_close(model);

    cam.render(world,4);
}

void gltf2_test_two() {
    hittable_list world;

    auto red = make_shared<diffuse_light>(color(5, 0, 0));

    tg3_model* model = gltf2_open("./gltf2s/CesiumMilkTruck.glb");

    gltf2_import_into_world(
                            model,
                            &world
                           );

    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.background = color(0,0,0);
    cam.defocus_angle = 0;

    cam.vfov = 40;
    cam.lookfrom = point3(8,7,5);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    gltf2_import_camera(*model, &cam);

    add_light_behind_cam(&world, cam);

    gltf2_close(model);

    cam.render(world,4);
}

void gltf2_test_three() {
    hittable_list world;

    tg3_model* model = gltf2_open("./gltf2s/new_dinner_lighting.glb");

    gltf2_import_into_world(
                            model,
                            &world
                           );

    camera cam;

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 100;
    cam.max_depth = 50;
    cam.background = color(0,0,0);
    cam.defocus_angle = 0;

    cam.vfov = 40;
    cam.lookfrom = point3(8,7,5);
    cam.lookat = point3(0,0,0);
    cam.vup = vec3(0,1,0);
    cam.background = color(0,0,0);

    gltf2_import_camera(*model, &cam);

    // add_light_behind_cam(&world, cam);

    gltf2_close(model);

    cam.render(world,8);
}

int main(int argc, char* argv[]){

    bool gltf2 = false;
    bool gltf2cam = false;
    bool flash = false;
    char* filename;
    camera cam;
    int thread_count = 1;

    for (int i = 1; i < argc; i++) {
        std::string_view arg = argv[i];

        if (arg == "--help") {
            std::cout << "help message";
            break;
        }

        else if (arg == "--sample") {
            if (i + 1 >= argc) {
                std::cerr << "Sample number required, --help for more info";
                return 1;
            }
            int choice = std::stoi(argv[++i]);
            switch(choice) {
            case 1: bouncing_spheres(); break;
            case 2: checkered_spheres(); break;
            case 3: earth(); break;
            case 4: perlin_spheres(); break;
            case 5: quads(); break;
            case 6: simple_light(); break;
            case 7: cornell_box(); break;
            case 8:cornelle_smoke(); break;
            case 9: book2_final(800, 10000, 40); break;
            case 10: cornelle_smoke_multithreading(); break;
            }

            break;
        }

        // gltf2 file import opt
        else if (arg == "--gltf2") {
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
            while (camopts) {
                std::string_view opt = argv[++i];

                if (opt == "default") {
                    cam.aspect_ratio = 1.0;
                    cam.image_width = 600;
                    cam.samples_per_pixel = 10;
                    cam.max_depth = 50;
                    cam.defocus_angle = 0;
                    cam.vfov = 40;
                    // cam.lookfrom = point3(8,7,5);
                    // cam.lookat = point3(0,0,0);
                    // cam.vup = vec3(0,1,0);
                    // cam.background = color(0,0,0);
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
                } else {
                    camopts = false;
                }
            }
            i--;
        }

        // add light behind camera opt
        else if (arg == "--flashon") {
            flash = true;
        }

        else if (arg == "--threads") {
            thread_count = std::atoi(argv[++i]);
        }

        else {
            std::cerr << "Invalid argument: " << argv[i];
        }
    }

    if (gltf2) {
        hittable_list world;
        tg3_model* model = gltf2_open(filename);

        gltf2_import_into_world(
                                model,
                                &world
                               );

        if (gltf2cam) {
            gltf2_import_camera(*model, &cam);
        }

        if (flash) {
            add_light_behind_cam(&world, cam);
        }

        gltf2_close(model);

        cam.render(world,thread_count);
    }

    return 0;
}
