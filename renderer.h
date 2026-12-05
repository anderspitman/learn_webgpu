#ifndef _RENDERER_H_
#define _RENDERER_H_

#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <webgpu/webgpu.h>


#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>


#define CHECK(success) do { if (!(success)) { fprintf(stderr, "Failed on line %d\n", __LINE__); exit(1); } } while (0)


typedef struct {
    float offset[2];
    float color[4];
} ShipInstance;

typedef struct {
    float color[4];
    float time;
    float window_width;
    float window_height;
    float _pad[1];
} MyUniforms;

typedef struct {
    WGPUInstance instance;
    WGPUAdapter adapter;
    WGPUDevice device;
    WGPUBufferDescriptor instance_buf_desc;
    WGPUQueue queue;
    WGPUBuffer instance_buf;
    WGPUSurfaceConfiguration surface_config;
    WGPUSurface surface;
    WGPUBuffer uniform_buf;
    MyUniforms uniforms;
    WGPURenderPipeline render_pipeline;
    WGPUBuffer point_buf;
    WGPUBuffer index_buf;
    WGPUBindGroup bind_group;
    WGPUPipelineLayout pipeline_layout;
    WGPUBindGroupLayout bind_group_layout;
    WGPUShaderModule shader_module;
    size_t num_indices;
    bool needs_reconfigure;
    ShipInstance* ship_instances;
    size_t num_ship_instances;
} Renderer;

typedef struct {
    int width;
    int height;
} State;


Renderer* renderer_create(State* s, GLFWwindow* window);
void renderer_render(Renderer* r, State* s);
void renderer_destroy(Renderer* r);

#endif /* _RENDERER_H_ */
