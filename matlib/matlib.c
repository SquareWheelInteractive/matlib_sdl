#include "matlib.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "glad/glad.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define FAST_OBJ_IMPLEMENTATION
#include "fast_obj.h"
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include "skeleton.h"
#include "global.h"

Global global;

void set_default_gl_state(){
    glad_glEnable(GL_DEPTH_TEST);
    glad_glEnable(GL_CULL_FACE);
    glad_glCullFace(GL_BACK);
    glad_glEnable(GL_BLEND);
    glad_glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
/* - - - Window related - - - */

bool init_window(const char* app_name, int width, int height){
    global.window_context.screen_width = width;
    global.window_context.screen_height = height;

    // Initialize SDL
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s\n", SDL_GetError());
        return -1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    // Create window
    global.window_context.window = SDL_CreateWindow(app_name, width, height, SDL_WINDOW_OPENGL);
    if (!global.window_context.window) {
        SDL_Log("Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }
    // Enable resizing
    if(!SDL_SetWindowResizable(global.window_context.window, true)){
        SDL_Log("Setting window to resizable has failed: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }

    SDL_GLContext context = SDL_GL_CreateContext(global.window_context.window);
    if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        SDL_Log("Failed to load OpenGL\n");
        return -1;
    }

    // Enable vsync
    if (!SDL_GL_SetSwapInterval(1)) {
        SDL_Log("VSync failed: %s", SDL_GetError());
    }

    glad_glViewport(0,0, width, height);

    set_default_gl_state();

    #ifdef DEBUG_INFO
    SDL_Log("DEBUG LOG: WINDOW WIDTH x HEIGHT: %ix%i", global.window_context.screen_width, global.window_context.screen_height);
    SDL_Log("DEBUG LOG: OPENGL RENDERER: %s", glGetString(GL_RENDERER));
    SDL_Log("DEBUG LOG: OPENGL VERSION: %s", glGetString(GL_VERSION));
    #endif

    return 1;
}

bool window_should_close(){
    global.input.is_event_down = false;
    global.input.is_event_up = false;
    global.window_context.has_resized = false;
    global.input.mouse.wheel.delta_x = 0;
    global.input.mouse.wheel.delta_y = 0;
    global.input.mouse.delta_x = 0;
    global.input.mouse.delta_y = 0;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                return true;
                break;
            case SDL_EVENT_KEY_DOWN:
                global.input.is_event_down = true;
                global.input.scan_code = event.key.scancode;
                break;
            case SDL_EVENT_KEY_UP:
                global.input.is_event_up = true;
                global.input.scan_code = event.key.scancode;
                break;
            case SDL_EVENT_WINDOW_RESIZED:
                global.window_context.screen_width = event.window.data1;
                global.window_context.screen_height = event.window.data2;
                global.window_context.has_resized = true;
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                global.input.mouse.wheel.delta_x = event.wheel.x;
                global.input.mouse.wheel.delta_y = event.wheel.y;
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                global.input.mouse.button_is_pressed = event.button.down;
                global.input.mouse.button_idx = event.button.button;
                break;
            case SDL_EVENT_MOUSE_BUTTON_UP:
                global.input.mouse.button_is_pressed = event.button.down;
                global.input.mouse.button_idx = event.button.button;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                global.input.mouse.delta_x = event.motion.xrel;
                global.input.mouse.delta_y = event.motion.yrel;
                break;
        }
    }

    global.input.keyboard.keys = SDL_GetKeyboardState(NULL);
    return false;
}

void close_window(){
    SDL_DestroyWindow(global.window_context.window);
    SDL_Quit();
}

/* - - - Model related - - - */

static int is_file_extension(const char* filename, const char* extension) {
    size_t file_len = strlen(filename);
    size_t ext_len = strlen(extension);

    if (ext_len > file_len)
        return 0;

    return strcmp(filename + file_len - ext_len, extension) == 0;
}

void draw_model(Model* model, Camera* cam, Color ambient){
    if(!model || !cam || !model->meshes) return;

    glad_glUseProgram(model->material.shader);

    unsigned int model_loc    = glad_glGetUniformLocation(model->material.shader, "model");
    unsigned int view_loc     = glad_glGetUniformLocation(model->material.shader, "view");
    unsigned int proj_loc     = glad_glGetUniformLocation(model->material.shader, "projection");
    unsigned int ambient_loc  = glad_glGetUniformLocation(model->material.shader, "ambient");
    unsigned int view_pos_loc = glad_glGetUniformLocation(model->material.shader, "view_pos");

    mat4s T = glms_translate_make(model->transform.translation);
    mat4s R = glms_quat_mat4(glms_euler_xyz_quat(model->transform.rotation));
    mat4s S = glms_scale_make(model->transform.scale);
    mat4s local_transform = glms_mat4_mul(T, glms_mat4_mul(R, S));

    glad_glUniformMatrix4fv(model_loc, 1, GL_FALSE, (const float*)local_transform.raw);
    glad_glUniformMatrix4fv(view_loc , 1, GL_FALSE, (const float*)cam->view_matrix.raw);
    glad_glUniformMatrix4fv(proj_loc , 1, GL_FALSE, (const float*)cam->proj_matrix.raw);
    glad_glUniform4f(ambient_loc, ambient.r, ambient.g, ambient.b, ambient.a);
    glad_glUniform3f(view_pos_loc, cam->position.x, cam->position.y, cam->position.z);

    if(model->material.albedo.id > 0)
        glad_glBindTexture(GL_TEXTURE_2D, model->material.albedo.id);

    for (size_t i = 0; i < model->mesh_count; i++) {

        glad_glBindVertexArray(model->meshes[i].vao);
        if(model->meshes[i].index_count > 0)
            glad_glDrawElements(GL_TRIANGLES, model->meshes[i].index_count, GL_UNSIGNED_INT, 0);
        else
            glad_glDrawArrays(GL_TRIANGLES, 0, model->meshes[i].vertex_count);

        glad_glBindVertexArray(0);
    }
    glad_glBindTexture(GL_TEXTURE_2D, 0);
    glad_glUseProgram(0);
}

void free_model(Model* model){
    if(!model)return;
    for (size_t i = 0; i< model->mesh_count; i++) {
        free_mesh(&model->meshes[i]);
    }

    if(model->meshes != NULL)
        free(model->meshes);

    skeleton_free(&model->skeleton);
}

/* - - - Mesh related - - - */
Mesh* load_meshes_gltf(const char* filename, cgltf_data* data, unsigned int* mesh_count){
    assert(data);

    *mesh_count = data->meshes_count;
    
    Mesh* meshes_out = malloc(sizeof(Mesh) * *mesh_count);

    for (size_t i = 0 ; i < *mesh_count; i++) {
        meshes_out[i] = load_mesh_gltf(data, i);
    }

    return meshes_out;
}

Mesh load_mesh_gltf(cgltf_data* data, int mesh_index) {
    assert(data);
    Mesh mesh_out = {0};

    if (mesh_index >= data->meshes_count) {
        return mesh_out;
    }

    cgltf_mesh* gltf_mesh = &data->meshes[mesh_index];
    if (gltf_mesh->primitives_count == 0) {
        return mesh_out;
    }

    unsigned int total_vertices = 0;
    unsigned int total_indices = 0;

    for (unsigned int p = 0; p < gltf_mesh->primitives_count; p++) {
        cgltf_primitive* prim = &gltf_mesh->primitives[p];
        for (unsigned int k = 0; k < prim->attributes_count; k++) {
            if (prim->attributes[k].type == cgltf_attribute_type_position) {
                total_vertices += prim->attributes[k].data->count;
                break;
            }
        }
        if (prim->indices) {
            total_indices += prim->indices->count;
        }
    }

    if (total_vertices == 0) {
        return mesh_out;
    }

    mesh_out.vertex_count = total_vertices;
    mesh_out.index_count = total_indices;

    mesh_out.positions  = (float*)calloc(total_vertices * 3, sizeof(float));
    mesh_out.normals    = (float*)calloc(total_vertices * 3, sizeof(float));
    mesh_out.tex_coords = (float*)calloc(total_vertices * 2, sizeof(float));
    mesh_out.bone_ids   = (uint8_t*)calloc(total_vertices * 4, sizeof(uint8_t));
    mesh_out.weights    = (float*)calloc(total_vertices * 4, sizeof(float));
    if (total_indices > 0) {
        mesh_out.indices = (uint32_t*)malloc(total_indices * sizeof(uint32_t));
    }

    unsigned int vertex_cursor = 0;
    unsigned int index_cursor = 0;

    for (unsigned int p = 0; p < gltf_mesh->primitives_count; ++p) {
        cgltf_primitive* prim = &gltf_mesh->primitives[p];
        unsigned int prim_verts = 0;

        for (unsigned int k = 0; k < prim->attributes_count; ++k) {
            cgltf_attribute* attr = &prim->attributes[k];
            cgltf_accessor* accessor = attr->data;

            int float_count = cgltf_accessor_unpack_floats(accessor, NULL, 0);
            float* num_buffer = (float*)malloc(sizeof(float) * float_count);
            cgltf_accessor_unpack_floats(accessor, num_buffer, float_count);
            int num_components = cgltf_num_components(accessor->type);

            if (attr->type == cgltf_attribute_type_position) {
                prim_verts = accessor->count;
                for (unsigned int v = 0; v < accessor->count; ++v) {
                    unsigned int dst = vertex_cursor + v;
                    mesh_out.positions[dst * 3 + 0] = num_buffer[v * num_components + 0];
                    mesh_out.positions[dst * 3 + 1] = num_buffer[v * num_components + 1];
                    mesh_out.positions[dst * 3 + 2] = num_buffer[v * num_components + 2];
                }
            } else if (attr->type == cgltf_attribute_type_normal) {
                for (unsigned int v = 0; v < accessor->count; ++v) {
                    unsigned int dst = vertex_cursor + v;
                    mesh_out.normals[dst * 3 + 0] = num_buffer[v * num_components + 0];
                    mesh_out.normals[dst * 3 + 1] = num_buffer[v * num_components + 1];
                    mesh_out.normals[dst * 3 + 2] = num_buffer[v * num_components + 2];
                }
            } else if (attr->type == cgltf_attribute_type_texcoord) {
                for (unsigned int  v = 0; v < accessor->count; ++v) {
                    unsigned int  dst = vertex_cursor + v;
                    mesh_out.tex_coords[dst * 2 + 0] = num_buffer[v * num_components + 0];
                    mesh_out.tex_coords[dst * 2 + 1] = 1.0f - num_buffer[v * num_components + 1];
                }
            } else if (attr->type == cgltf_attribute_type_joints) {
                for (unsigned int  v = 0; v < accessor->count; ++v) {
                    unsigned int  dst = vertex_cursor + v;
                    mesh_out.bone_ids[dst * 4 + 0] = (uint8_t)num_buffer[v * num_components + 0];
                    mesh_out.bone_ids[dst * 4 + 1] = (uint8_t)num_buffer[v * num_components + 1];
                    mesh_out.bone_ids[dst * 4 + 2] = (uint8_t)num_buffer[v * num_components + 2];
                    mesh_out.bone_ids[dst * 4 + 3] = (uint8_t)num_buffer[v * num_components + 3];
                }
            } else if (attr->type == cgltf_attribute_type_weights) {
                for (unsigned int  v = 0; v < accessor->count; ++v) {
                    unsigned int  dst = vertex_cursor + v;
                    mesh_out.weights[dst * 4 + 0] = num_buffer[v * num_components + 0];
                    mesh_out.weights[dst * 4 + 1] = num_buffer[v * num_components + 1];
                    mesh_out.weights[dst * 4 + 2] = num_buffer[v * num_components + 2];
                    mesh_out.weights[dst * 4 + 3] = num_buffer[v * num_components + 3];
                }
            }

            free(num_buffer);
        }

        if (prim->indices && mesh_out.indices) {
            for (unsigned int i = 0; i < prim->indices->count; ++i) {
                uint32_t raw_idx = (uint32_t)cgltf_accessor_read_index(prim->indices, i);
                mesh_out.indices[index_cursor + i] = (uint32_t)(vertex_cursor + raw_idx);
            }
            index_cursor += prim->indices->count;
        }

        vertex_cursor += prim_verts;
    }

    glad_glGenVertexArrays(1, &mesh_out.vao);
    glad_glBindVertexArray(mesh_out.vao);
    glad_glGenBuffers(5, mesh_out.vbo_ids);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_POSITION]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 3 * sizeof(float), mesh_out.positions, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_POSITION, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_POSITION);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_NORMAL]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 3 * sizeof(float), mesh_out.normals, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_NORMAL, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_NORMAL);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_TEX_COORDS]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 2 * sizeof(float), mesh_out.tex_coords, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_TEX_COORDS, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_TEX_COORDS);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_BONE_IDS]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 4 * sizeof(uint8_t), mesh_out.bone_ids, GL_STATIC_DRAW);
    glad_glVertexAttribIPointer(ATTRIB_BONE_IDS, 4, GL_UNSIGNED_BYTE, 4 * sizeof(uint8_t), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_BONE_IDS);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_WEIGHTS]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 4 * sizeof(float), mesh_out.weights, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_WEIGHTS, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_WEIGHTS);

    if (mesh_out.index_count > 0 && mesh_out.indices) {
        unsigned int ebo;
        glad_glGenBuffers(1, &ebo);
        glad_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glad_glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh_out.index_count * sizeof(uint32_t), mesh_out.indices, GL_STATIC_DRAW);
    }

    glad_glBindVertexArray(0);
    glad_glBindBuffer(GL_ARRAY_BUFFER, 0);
    glad_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    return mesh_out;
}

Model load_model(const char* file_name){
    Model model_out = {0};
    model_out.transform.translation = glms_vec3_zero();
    model_out.transform.rotation = glms_vec3_zero();
    model_out.transform.scale= glms_vec3_one();
    model_out.material.shader = 0;
    model_out.material.albedo = (Texture){0};
    model_out.skeleton = (Skeleton){0};
    model_out.meshes = NULL;
    model_out.mesh_count = 0;

    if(is_file_extension(file_name , ".obj")){
        model_out.meshes = malloc(sizeof(Model));
        model_out.mesh_count = 1;
        model_out.meshes[0] = load_mesh_obj(file_name);
    }
    if(is_file_extension(file_name, ".glb") || is_file_extension(file_name, ".gltf")){
        cgltf_options options = {0};
        cgltf_data* data = NULL;
    
        cgltf_result result = cgltf_parse_file(&options, file_name, &data);
    
        if (result == cgltf_result_success) {
            cgltf_load_buffers(&options, data, file_name);
            model_out.meshes = load_meshes_gltf(file_name, data, &model_out.mesh_count);
            skeleton_load(&model_out.skeleton, data, 0);

            cgltf_free(data);
        }
        #ifdef DEBUG_INFO
        if(result == cgltf_result_file_not_found){
            printf("WARNING!! DEBUG LOG: gltf file '%s' not found\n", file_name);
            exit(1);
        }
        #endif
    }
    #ifdef DEBUG_INFO
        printf("DEBUG LOG: Model '%s' loaded successfully\n", file_name);
    #endif

    return model_out;
}
/* ------------- WARNING!!!!! --------------
    Meshes need to be triangulated
-------------------------------------------- */
Mesh load_mesh_obj(const char* path){
    Mesh mesh_out = {0};
    mesh_out.positions = NULL;
    mesh_out.normals= NULL;
    mesh_out.tex_coords= NULL;
    mesh_out.bone_ids= NULL;
    mesh_out.weights= NULL;

    fastObjMesh* mesh = fast_obj_read(path);
    #ifdef DEBUG_INFO
    if(!mesh){
        printf("WARNING!! DEBUG LOG: OBJ file '%s' not found\n", path);
    }
    #endif
    if(!mesh)
        return mesh_out;

    unsigned int vertices_count = mesh->face_count * 3;
    mesh_out.vertex_count       = vertices_count;
    mesh_out.index_count        = mesh->index_count;

    mesh_out.positions   = malloc(vertices_count * 3 * sizeof(float));
    mesh_out.normals     = malloc(vertices_count * 3 * sizeof(float));
    mesh_out.tex_coords  = malloc(vertices_count * 2 * sizeof(float));
    mesh_out.indices     = malloc(mesh->index_count * sizeof(unsigned int));

    for (unsigned int i = 0; i < mesh->index_count; i++) {
        fastObjIndex inx = mesh->indices[i];

        mesh_out.positions[i * 3 + 0] = mesh->positions[inx.p * 3 + 0];
        mesh_out.positions[i * 3 + 1] = mesh->positions[inx.p * 3 + 1];
        mesh_out.positions[i * 3 + 2] = mesh->positions[inx.p * 3 + 2];

        if(inx.n < mesh->normal_count){
            mesh_out.normals[i * 3 + 0] = mesh->normals[inx.n * 3 + 0];
            mesh_out.normals[i * 3 + 1] = mesh->normals[inx.n * 3 + 1];
            mesh_out.normals[i * 3 + 2] = mesh->normals[inx.n * 3 + 2];
        }else{
            mesh_out.normals[i * 3 + 0] = 0.0f;
            mesh_out.normals[i * 3 + 1] = 0.0f;
            mesh_out.normals[i * 3 + 2] = 0.0f;
        }

        if(inx.t < mesh->texcoord_count){
            mesh_out.tex_coords[i * 2 + 0] = mesh->texcoords[inx.t * 2 + 0];
            mesh_out.tex_coords[i * 2 + 1] = mesh->texcoords[inx.t * 2 + 1];
        }else{
            mesh_out.tex_coords[i * 2 + 0] = 0.0f;
            mesh_out.tex_coords[i * 2 + 1] = 0.0f;
        }

        mesh_out.indices[i] = i;
    }

    fast_obj_destroy(mesh);

    glad_glGenVertexArrays(1, &mesh_out.vao);
    glad_glBindVertexArray(mesh_out.vao);

    glad_glGenBuffers(3, mesh_out.vbo_ids);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_POSITION]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 3 * sizeof(float), mesh_out.positions, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_POSITION, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_POSITION);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_NORMAL]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 3 * sizeof(float), mesh_out.normals, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_NORMAL, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_NORMAL);

    glad_glBindBuffer(GL_ARRAY_BUFFER, mesh_out.vbo_ids[ATTRIB_TEX_COORDS]);
    glad_glBufferData(GL_ARRAY_BUFFER, mesh_out.vertex_count * 2 * sizeof(float), mesh_out.tex_coords, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(ATTRIB_TEX_COORDS, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(ATTRIB_TEX_COORDS);

    unsigned int ebo;
    glad_glGenBuffers(1, &ebo);
    glad_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glad_glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh_out.index_count * sizeof(unsigned int), mesh_out.indices, GL_STATIC_DRAW);

    glad_glBindVertexArray(0);
    glad_glBindBuffer(GL_ARRAY_BUFFER, 0);
    glad_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    return mesh_out;
}

void free_mesh(Mesh* mesh){
    assert(mesh);

    if(mesh->positions != NULL)
        free(mesh->positions);
    if(mesh->normals != NULL)
        free(mesh->normals);
    if(mesh->tex_coords != NULL)
        free(mesh->tex_coords);
    if(mesh->indices != NULL)
        free(mesh->indices);
    if(mesh->bone_ids != NULL)
        free(mesh->bone_ids);
    if(mesh->weights != NULL)
        free(mesh->weights);
}

/* - - - Input related - - - */

static bool key_is_pressed[128];
bool is_key_pressed_once(KeyCode scan_code){
    if(global.input.is_event_down && key_is_pressed[scan_code] == false){
        if(global.input.scan_code == (SDL_Scancode)scan_code){
            key_is_pressed[scan_code] = true;
            return true;
        }
    }
    if(global.input.is_event_up && key_is_pressed[scan_code] == true){
        if(global.input.scan_code == (SDL_Scancode)scan_code){
            key_is_pressed[scan_code] = false;
            return false;
        }
    }
   
    return false;
}
bool is_key_pressed(KeyCode scan_code){
    return global.input.keyboard.keys[(SDL_Scancode)scan_code];
}

char* get_file_content(const char* fileName){
    FILE *fp;
    long size = 0;
    char* file_content;
    
    /* Read File to get size */
    fp = fopen(fileName, "rb");
    if(fp == NULL) {
        return NULL;
    }
    fseek(fp, 0L, SEEK_END);
    size = ftell(fp)+1;
    fclose(fp);
    /* Read File for Content */
    fp = fopen(fileName, "r");
    file_content = (char*)memset(malloc(size), '\0', size);
    fread(file_content, 1, size-1, fp);
    fclose(fp);

    return file_content;
}
unsigned int create_shader_program(const char* vert_shader_path, const char* frag_shader_path){
    const char* vert = get_file_content(vert_shader_path);
    if(vert == NULL){
        printf("shader: %s couldn't be created\n", vert_shader_path);
        
        return -1;
    }
    unsigned int vert_shader = glad_glCreateShader(GL_VERTEX_SHADER);
    glad_glShaderSource(vert_shader, 1, &vert, NULL);
    glad_glCompileShader(vert_shader);

    const char* frag = get_file_content(frag_shader_path);
    if(frag == NULL){
        printf("shader: %s couldn't be created\n", frag_shader_path);
        return -1;
    }
    unsigned int frag_shader= glad_glCreateShader(GL_FRAGMENT_SHADER);
    glad_glShaderSource(frag_shader, 1, &frag, NULL);
    glad_glCompileShader(frag_shader);
    unsigned int shader_prog = glad_glCreateProgram();
    glad_glAttachShader(shader_prog, vert_shader);
    glad_glAttachShader(shader_prog, frag_shader);
    glad_glLinkProgram(shader_prog);

    glad_glDeleteShader(vert_shader);
    glad_glDeleteShader(frag_shader);
    GLint success;
    glGetProgramiv(shader_prog, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shader_prog, 512, NULL, infoLog);
        printf("Shader link error:\n%s\n", infoLog);
    }

    free((void*)vert);
    free((void*)frag);
    glad_glUseProgram(0);

    return shader_prog;
}

void clear_background(Color color){
    glad_glClearColor(color.r,color.g,color.b, color.a);
}

static void update_camera_view_matrix(Camera* cam){
    cam->view_matrix = glms_lookat(cam->position, cam->target, cam->up);
}
void update_camera_projection_matrix(Camera* camera, float aspect_ratio, float near, float far){
    switch (camera->type) {
        case CAMERA_PERSPECTIVE:
            camera->proj_matrix = glms_perspective(camera->fov * DEG2RAD, aspect_ratio, near, far);
            break;
        case CAMERA_ORTHO:
            ;float halfHeight = camera->zoom;
            float halfWidth = camera->zoom * aspect_ratio;

            camera->proj_matrix = glms_ortho(
                -halfWidth,
                 halfWidth,
                -halfHeight,
                 halfHeight,
                0.01f,
                100.0f
            );
            break;
        default:
            printf("CAMERA CREATION ERROR: try using the correct enum values\n");
            break;
    }
}

static void handle_window_resize(Camera* cam){
    if(global.window_context.has_resized){
        glad_glViewport(0,0, global.window_context.screen_width, global.window_context.screen_height);
        float aspect_ratio = (float)global.window_context.screen_width / global.window_context.screen_height;
        update_camera_projection_matrix(cam, aspect_ratio, 0.05f, 100.0f);
    }
}

void begin_drawing(Camera* cam){
    glad_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    update_camera_view_matrix(cam);
    handle_window_resize(cam);
}
void end_drawing(){
    SDL_GL_SwapWindow(global.window_context.window);
}

void set_camera_fov(Camera* camera, float fov){
    if(camera->type == CAMERA_ORTHO){
        printf("You can't change fov of an orthographic camera,\nmaybe you mean to change the zoom\n");
        return;
    }

    camera->fov = fov;
    float aspect = (float)global.window_context.screen_width / global.window_context.screen_height;
    update_camera_projection_matrix(camera, aspect, 0.05f, 100.0f);
}

Camera create_and_init_camera(CameraProjectionType type){
    Camera cam = {0};

    cam.type = type;
    cam.fov = 70;
    cam.target = (vec3s){.x = 0, .y = 0, .z = 0};
    cam.position = (vec3s){.x = 0, .y = 0, .z = 2};
    cam.up = (vec3s){0,1,0};
    cam.zoom = 1;
    float aspect = (float)global.window_context.screen_width / global.window_context.screen_height;

    update_camera_projection_matrix(&cam, aspect, 0.05f, 100.0f);
    update_camera_view_matrix(&cam);

    return cam;
}
Texture load_texture(const char* path, int filter){
    Texture texture = {0};
    glad_glGenTextures(1, &texture.id);
    glad_glBindTexture(GL_TEXTURE_2D, texture.id);

    unsigned int gl_filter;
    switch (filter) {
        case TEX_FILTER_LINEAR:
            gl_filter = GL_LINEAR;
            break;
        case TEX_FILTER_NEAREST:
            gl_filter = GL_NEAREST;
            break;
        default:
            gl_filter = TEX_FILTER_NEAREST;
            break;
    }

    stbi_set_flip_vertically_on_load(1);
    unsigned char* data = stbi_load(path, &texture.width, &texture.height, &texture.channels, 0);
    if(data){
        switch (texture.channels) {
            case 3:
                glad_glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter);
                glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter);
                glad_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, texture.width, texture.height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
                glad_glGenerateMipmap(GL_TEXTURE_2D);
                break;
            case 4:
                glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter);
                glad_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter);
                glad_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.width, texture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
                glad_glGenerateMipmap(GL_TEXTURE_2D);
                break;
        }
    }
    else{
        #ifdef DEBUG_INFO
            printf("WARNING!! DEBUG LOG: Texture file '%s' not found\n", path);
        #endif
    }

    stbi_image_free(data);

    #ifdef DEBUG_INFO
        GLenum err;
        while ((err = glGetError()) != GL_NO_ERROR) {
            printf("WARNING!! DEBUG LOG: Texture loading OpenGL Error = %i\n",err);
        }

        printf("DEBUG LOG: Texture '%s' loaded successfully\n", path);
    #endif

    glad_glBindTexture(GL_TEXTURE_2D, 0);

    return texture;
}

static float pitch = 0, yaw = -90;
static bool cursor_captured = false;
vec3s smooth_target = GLMS_VEC3_ZERO;
void camera_move(Camera* camera, float sens, float move_speed, float dt){
    SDL_SetWindowRelativeMouseMode(global.window_context.window, cursor_captured);
    if(is_key_pressed_once(KEY_CODE_ESCAPE)){
        cursor_captured = !cursor_captured;
    }

    /* -- Getting mouse delta every frame to avoid camera snapping / jump when cursor is recaptured -- */
    vec2s mouse_delta = (vec2s){global.input.mouse.delta_x,
                          global.input.mouse.delta_y};

    if(!cursor_captured) return;

    yaw += mouse_delta.x * sens;
    pitch += -mouse_delta.y * sens;
    if(pitch > 89) pitch = 89;
    if(pitch < -89) pitch = -89;

    float ry = yaw * DEG2RAD;
    float rp = pitch * DEG2RAD;

    vec3s target = (vec3s){.x = cosf(ry) * cosf(rp),
                           .y = sinf(rp),
                           .z = sinf(ry) * cosf(rp)};
    smooth_target = glms_vec3_lerp(smooth_target, target, dt * 15);

    vec3s forward = glms_vec3_normalize(glms_vec3_sub(camera->target, camera->position));
    vec3s right = glms_vec3_normalize(glms_vec3_cross(forward, camera->up));

    vec3s dir = {0};
    if (is_key_pressed(KEY_CODE_W))
        dir = glms_vec3_add(dir, forward);
    if (is_key_pressed(KEY_CODE_S))
        dir = glms_vec3_sub(dir, forward);
    if (is_key_pressed(KEY_CODE_D))
        dir = glms_vec3_add(dir, right);
    if (is_key_pressed(KEY_CODE_A))
        dir = glms_vec3_sub(dir, right);
    if (is_key_pressed(KEY_CODE_SPACE))
        dir = glms_vec3_add(dir, camera->up);

    dir = glms_vec3_normalize(dir);

    camera->position = glms_vec3_add(camera->position, glms_vec3_scale(dir, move_speed * dt));
    camera->target = glms_vec3_add(camera->position, smooth_target);
}

static float last_time = 0;
float get_frame_time(){
    float curr_time = SDL_GetTicks() * 0.001;

    float delta =  curr_time - last_time;
    last_time = curr_time;;
    return delta;
}

/* ----------------------------------------------------------------------------------------
    Animates model skeleton, calculates final bone matrices and upload them to GPU 
   ----------------------------------------------------------------------------------------*/
void update_model_animation(Model* model, int anim_index, float dt){
    model->skeleton.anim_state.clip_index = anim_index;
    float t = skeleton_advance(&model->skeleton, dt);
    skeleton_update(&model->skeleton, t);

    glad_glUseProgram(model->material.shader);

    int loc = glad_glGetUniformLocation(model->material.shader, "u_bone_matrices");

    if (loc != -1) {
        glad_glUniformMatrix4fv(
            loc,
            model->skeleton.bone_count,
            GL_FALSE,
            (float *)model->skeleton.final_matrices);
    }

    glad_glUseProgram(0);
}

/* - - - Cube map - - - */

CubeMap load_cubemap(char** faces_path){
    CubeMap cubemap = {0};
    cubemap.shader = create_shader_program("./shaders/cubemap_vert.glsl", "./shaders/cubemap_frag.glsl");
    float skyboxVertices[] = {
        // positions          
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f,  1.0f
    };
    glad_glGenVertexArrays(1, &cubemap.vao);
    glad_glBindVertexArray(cubemap.vao);
    glad_glGenBuffers(1, &cubemap.vbo);
    glad_glBindBuffer(GL_ARRAY_BUFFER, cubemap.vbo);
    glad_glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);
    glad_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glad_glEnableVertexAttribArray(0);

    glad_glGenTextures(1, &cubemap.cubemap_tex);
    glad_glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap.cubemap_tex);

    glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glad_glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < 6; i++) {
        unsigned char *data = stbi_load(faces_path[i], &width, &height, &nrChannels, 0);
        if (data) {
            switch (nrChannels) {
                case 3:
                    glad_glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glad_glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 
                         0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data );
                    break;
                case 4:
                    glad_glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 
                         0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );
                    break;
            }
            stbi_image_free(data);
        }
        else {
            #ifdef DEBUG_INFO
                printf("WARNING!! DEBUG LOG: Cubemap texture file '%s' not found\n", faces_path[i]);
            #endif
            stbi_image_free(data);
        }
    }
    #ifdef DEBUG_INFO
        printf("DEBUG LOG: Cubemap loaded successfully\n");
    #endif

    return cubemap;
}
void draw_cubemap(CubeMap cubemap, Camera camera){
    glad_glDepthFunc(GL_LEQUAL);
    glad_glUseProgram(cubemap.shader);

    int view_loc       = glad_glGetUniformLocation(cubemap.shader, "view");
    int projection_loc = glad_glGetUniformLocation(cubemap.shader, "proj");

    mat4s view_no_translation = glms_mat4_ins3(
        glms_mat4_pick3(camera.view_matrix),
        glms_mat4_identity()
    );
    glad_glUniformMatrix4fv(projection_loc, 1, GL_FALSE, (const float*)camera.proj_matrix.raw);
    glad_glUniformMatrix4fv(view_loc, 1, GL_FALSE, (const float*)view_no_translation.raw);

    glad_glActiveTexture(GL_TEXTURE0);
    glad_glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap.cubemap_tex);

    glad_glBindVertexArray(cubemap.vao);
    glad_glDrawArrays(GL_TRIANGLES, 0, 36);
    glad_glDepthFunc(GL_LESS);    
}

BoundingBox get_model_bouding_box(Model model){
    BoundingBox bb;
    bb.min = (vec3s){FLT_MAX, FLT_MAX, FLT_MAX};
    bb.max = (vec3s){-FLT_MAX, -FLT_MAX, -FLT_MAX};

    unsigned int vertex_count = model.meshes[0].vertex_count;

    for (unsigned int i = 0; i < vertex_count * 3; i += 3) {
        vec3s curr_pos;
        curr_pos.x = model.meshes[0].positions[i + 0];
        curr_pos.y = model.meshes[0].positions[i + 1];
        curr_pos.z = model.meshes[0].positions[i + 2];

        if(curr_pos.x < bb.min.x) bb.min.x = curr_pos.x;
        if(curr_pos.y < bb.min.y) bb.min.y = curr_pos.y;
        if(curr_pos.z < bb.min.z) bb.min.z = curr_pos.z;

        if(curr_pos.x > bb.max.x) bb.max.x = curr_pos.x;
        if(curr_pos.y > bb.max.y) bb.max.y = curr_pos.y;
        if(curr_pos.z > bb.max.z) bb.max.z = curr_pos.z;
    }

    return bb;
}

char* format_text(const char* fmt, ...) {
    static char buffer[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    return buffer;
}
