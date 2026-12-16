#include "matlib/matlib.h"
#include "glad/glad.h"
#include "matlib/lights.h"
#include "matlib/text.h"
#include "matlib/global.h"

#define WIDTH 800
#define HEIGHT 600

int main() {
    // initialize window
    if(!init_window("demo", WIDTH, HEIGHT)){
        printf("failed to init sdl window\n");
    }
    char* sky_box_textures[6] = {
        "resources/sky_sunset/right.png",
        "resources/sky_sunset/left.png",
        "resources/sky_sunset/top.png",
        "resources/sky_sunset/bottom.png",
        "resources/sky_sunset/front.png",
        "resources/sky_sunset/back.png"
    };
    CubeMap cube_map = load_cubemap(sky_box_textures);

    unsigned int light_shader = create_shader_program("./shaders/lighting_vert.glsl", "./shaders/lighting_frag.glsl");
    unsigned int skinning_shader= create_shader_program("./shaders/skinning_vert.glsl", "./shaders/lighting_frag.glsl");

    Camera cam = create_and_init_camera(CAMERA_PERSPECTIVE);
    set_camera_fov(&cam, 80);

    Model house = load_model("./resources/medieval_house.obj");
    house.material.shader = light_shader;
    house.material.albedo = load_texture("./resources/houseTexture.png", TEX_FILTER_NEAREST);

    Light light = create_light(LIGHT_TYPE_SPOT, (vec3s){3,1,0}, WHITE, 5, glms_vec3_zero(), 0);
    Light sun = create_light(LIGHT_TYPE_DIRECTIONAL, glms_vec3_zero(), (Color){0.8f,0.75f,0.65f,1}, 0, (vec3s){-1,-1,-0.5f}, 1);
    light.intensity = 4;
    sun.intensity = 2;

    Model man = load_model("./resources/CesiumMan.glb");
    man.material.shader = skinning_shader;
    man.material.albedo = load_texture("./resources/CesiumMan_img0.jpg", TEX_FILTER_LINEAR);

    TextFont font;
    text_font_load(&font, "./resources/Redaction35-Regular.ttf", 32.0f);
    //main loop
    while (!window_should_close()) {
        light.position = cam.position;
        light.direction = glms_vec3_sub(cam.target, cam.position);

        if(is_key_pressed_once(KEY_CODE_F)){
            light.enabled = !light.enabled;
        }

        double dt = get_frame_time();
        camera_move(&cam, 0.2f, 2.0f, dt);

        update_model_animation(&man, 0, dt);

        update_light_values(light, light_shader);
        update_light_values(sun, light_shader);
        update_light_values(light, skinning_shader);
        update_light_values(sun, skinning_shader);

        begin_drawing(&cam);
        clear_background(BLACK);

        draw_model(&house, &cam, (Color){0.7f, 0.65f, 0.75f, 1});
        draw_model(&man, &cam, (Color){0.7f, 0.65f, 0.75f, 1});

        draw_cubemap(cube_map, cam);

        begin_text(&font, global.window_context.screen_width, global.window_context.screen_height);

        draw_text_format(&font, 32, 32, 1, 1, 1, 1, "This is demo text\n");
        draw_text_format(&font, 32, 64, 1, 1, 0.33f, 1, "Flashlight (F): %s", light.enabled ? "on" : "off");

        end_text(&font);

        end_drawing();
    }

    text_font_free(&font);
    free_model(&house);
    free_model(&man);

    close_window();

    return 0;
}
