#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <webgpu/webgpu.h>
#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include "gen_shader.h"


#define CHECK(success) do { if (!(success)) { fprintf(stderr, "Failed on line %d\n", __LINE__); exit(1); } } while (0)


typedef struct {
    bool operation_ended;
    bool mapping_successful;
} BufferMapContext;

typedef struct {
    float color[4];
    float time;
    float window_width;
    float window_height;
    float _pad[1];
} MyUniforms;

typedef struct {
    float offset[2];
    float color[4];
} ShipInstance;


void sleep_ms(uint64_t ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

uint32_t divide_and_ceil(uint32_t a, uint32_t b) {
    return (a + b - 1) / b;
}

WGPUStringView to_wgpu_string_view(const char *c_str) {
    return (WGPUStringView) {
        .data = c_str,
        .length = strlen(c_str),
    };
}

void instance_wait_on(WGPUInstance instance, bool *done) {
    while (!(*done)) {
        wgpuInstanceProcessEvents(instance);
        if (*done) {
            break;
        }
        else {
            sleep_ms(200);
        }
    }
}

void on_adapter_request_ended(
    WGPURequestAdapterStatus status,
    WGPUAdapter adapter,
    WGPUStringView message,
    void *userdata1,
    void *userdata2
) {
    CHECK(status == WGPURequestAdapterStatus_Success);
    *(bool*)userdata1 = true;
    *(WGPUAdapter*)userdata2 = adapter;
}

void on_device_request_end(
    WGPURequestDeviceStatus status,
    WGPUDevice device,
    WGPUStringView message,
    void *userdata1,
    void *userdata2
) {
    CHECK(status == WGPURequestDeviceStatus_Success);
    *(WGPUDevice*)userdata1 = device;
    *(bool*)userdata2 = true;
}

void on_queue_work_done(
    WGPUQueueWorkDoneStatus status,
    WGPUStringView message,
    void *userdata1,
    void *userdata2
) {
    CHECK(status == WGPUQueueWorkDoneStatus_Success);
    bool *work_done = (bool*)userdata1;
    *work_done = true;
}

WGPUAdapter get_adapter(WGPUInstance instance, WGPURequestAdapterOptions adapter_options) {
    bool adapterReady = false;
    WGPUAdapter adapter = NULL;

    WGPURequestAdapterCallbackInfo cb_info = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    cb_info.mode = WGPUCallbackMode_AllowProcessEvents;
    cb_info.callback = on_adapter_request_ended;
    cb_info.userdata1 = &adapterReady;
    cb_info.userdata2 = &adapter;

    wgpuInstanceRequestAdapter(instance, &adapter_options, cb_info);

    instance_wait_on(instance, &adapterReady);

    return adapter;
}

WGPUDevice get_device(WGPUInstance instance, WGPUAdapter adapter) {

    WGPUDevice device = NULL;
    bool device_ready = false;

    WGPURequestDeviceCallbackInfo cb_info = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    cb_info.mode = WGPUCallbackMode_AllowProcessEvents;
    cb_info.callback = on_device_request_end;
    cb_info.userdata1 = &device;
    cb_info.userdata2 = &device_ready;

    wgpuAdapterRequestDevice(adapter, NULL, cb_info);

    instance_wait_on(instance, &device_ready);

    return device;
}


WGPUSurface create_surface(WGPUInstance instance, GLFWwindow *window) {

    WGPUSurfaceDescriptor surface_desc = WGPU_SURFACE_DESCRIPTOR_INIT;

    switch (glfwGetPlatform()) {
        case GLFW_PLATFORM_X11: {
            printf("X11\n");

            WGPUSurfaceSourceXlibWindow source = WGPU_SURFACE_SOURCE_XLIB_WINDOW_INIT;
            source.display = glfwGetX11Display();
            source.window = glfwGetX11Window(window);

            surface_desc.nextInChain = &source.chain;

            return wgpuInstanceCreateSurface(instance, &surface_desc);

            break;
        }
        case GLFW_PLATFORM_WAYLAND: {
            printf("Wayland\n");

            WGPUSurfaceSourceWaylandSurface source = WGPU_SURFACE_SOURCE_WAYLAND_SURFACE_INIT;
            source.display = glfwGetWaylandDisplay();
            source.surface = glfwGetWaylandWindow(window);

            surface_desc.nextInChain = &source.chain;

            return wgpuInstanceCreateSurface(instance, &surface_desc);

            break;
        }
    }

    return NULL;
}

typedef struct {
    float x;
    float y;
} Vec2;

Vec2 vec_dir(Vec2 v) {
    float len = sqrt((v.x * v.x) + (v.y * v.y));

    Vec2 dir;
    dir.x = v.x / len;
    dir.y = v.y / len;

    return dir;
}

Vec2 vec_normal(Vec2 v) {

    Vec2 normal;
    normal.x = -v.y;
    normal.y = v.x;

    return normal;
}

Vec2 vec_sub(Vec2 b, Vec2 a) {
    Vec2 sub;
    sub.x = b.x - a.x;
    sub.y = b.y - a.y;
    return sub;
}

Vec2 vec_mul(Vec2 v, float val) {
    Vec2 mul;
    mul.x = v.x * val;
    mul.y = v.y * val;
    return mul;
}

Vec2 vec_add(Vec2 v1, Vec2 v2) {
    Vec2 v;
    v.x = v1.x + v2.x;
    v.y = v1.y + v2.y;
    return v;
}

float vec_dot(Vec2 v1, Vec2 v2) {
    return (v1.x * v2.x) + (v1.y * v2.y);
}

Vec2 vec_rot(Vec2 v, float angle_rad) {
    float c = cos(angle_rad);
    float s = sin(angle_rad);

    Vec2 res;
    res.x = (v.x * c) - (v.y * s);
    res.y = (v.x * s) + (v.y * c);

    return res;
}

void vec_print(Vec2 v) {
    printf("(%.4f, %.4f)\n", v.x, v.y);
}

void calc_miter_verts(
    Vec2 prev_point,
    Vec2 cur_point,
    Vec2 next_point,
    float stroke_width,
    Vec2* left_vert,
    Vec2* right_vert
) {
    Vec2 v1 = vec_sub(cur_point, prev_point);
    Vec2 v2 = vec_sub(next_point, cur_point);

    Vec2 d1 = vec_dir(v1);
    Vec2 d2 = vec_dir(v2);

    Vec2 n1 = vec_normal(d1);
    Vec2 n2 = vec_normal(d2);

    printf("normals:\n");
    vec_print(n1);
    vec_print(n2);

    Vec2 left_vert_dir = vec_dir(vec_add(n1, n2));

    float dot = vec_dot(left_vert_dir, n1);
    float half_width = stroke_width / 2.0f;
    float miter_width = half_width / dot;

    *left_vert = vec_add(cur_point, vec_mul(left_vert_dir, miter_width));
    *right_vert = vec_add(cur_point, vec_mul(left_vert_dir, -miter_width));
}

void polyline(
    const Vec2* in_points,
    const size_t in_len,
    const float stroke_width,
    Vec2* out_vertices,
    size_t* num_vertices,
    uint16_t* out_indices,
    size_t* num_indices,
    const size_t max_vertices,
    bool closed
) {
    float half_width = stroke_width / 2.0f;

    size_t vert_idx = 0;

    if (closed) {
        // placeholders to be fixed up after loop
        out_vertices[vert_idx++] = (Vec2){0};
        out_vertices[vert_idx++] = (Vec2){0};
    }
    else {
        Vec2 v0_norm_dir = vec_dir(vec_normal(vec_sub(in_points[1], in_points[0])));
        out_vertices[vert_idx++] = vec_add(in_points[0], vec_mul(v0_norm_dir, half_width));
        out_vertices[vert_idx++] = vec_add(in_points[0], vec_mul(v0_norm_dir, -half_width));
    }

    for (size_t i = 1; i < (in_len - 1); ++i) {

        printf("Point:\n");

        Vec2 prev = in_points[i-1];
        Vec2 p = in_points[i];
        Vec2 next = in_points[i+1];

        Vec2 left_miter_vert;
        Vec2 right_miter_vert;
        calc_miter_verts(prev, p, next, stroke_width, &left_miter_vert, &right_miter_vert);

        out_vertices[vert_idx++] = left_miter_vert;
        out_vertices[vert_idx++] = right_miter_vert;
    }
    printf("\n");

    size_t ind_idx = 0;
    for (size_t i = 0; i < (in_len - 1); ++i) {
        size_t base = i*2;

        out_indices[ind_idx++] = base;
        out_indices[ind_idx++] = base + 1;
        out_indices[ind_idx++] = base + 2;

        out_indices[ind_idx++] = base + 2;
        out_indices[ind_idx++] = base + 1;
        out_indices[ind_idx++] = base + 3;
    }


    if (closed) {
        Vec2 cur_point = {0};
        Vec2 prev_point = {0};
        Vec2 next_point = {0};
        Vec2 left_miter_vert = {0};
        Vec2 right_miter_vert = {0}; 

        cur_point = in_points[in_len - 1];
        prev_point = in_points[in_len - 2];
        next_point = in_points[0];

        calc_miter_verts(prev_point, cur_point, next_point, stroke_width, &left_miter_vert, &right_miter_vert);

        out_vertices[vert_idx++] = left_miter_vert;
        out_vertices[vert_idx++] = right_miter_vert;

        cur_point = in_points[0];
        prev_point = in_points[in_len - 1];
        next_point = in_points[1];

        calc_miter_verts(prev_point, cur_point, next_point, stroke_width, &left_miter_vert, &right_miter_vert);

        out_vertices[0] = left_miter_vert;
        out_vertices[1] = right_miter_vert;

        size_t base = vert_idx - 2;
        out_indices[ind_idx++] = base;
        out_indices[ind_idx++] = base + 1;
        out_indices[ind_idx++] = 0;
        out_indices[ind_idx++] = 0;
        out_indices[ind_idx++] = base + 1;
        out_indices[ind_idx++] = 1;
    }
    else {
        Vec2 v_end_norm_dir = vec_dir(vec_normal(vec_sub(in_points[in_len - 1], in_points[in_len - 2])));
        out_vertices[vert_idx++] = vec_add(in_points[in_len - 1], vec_mul(v_end_norm_dir, half_width));
        out_vertices[vert_idx++] = vec_add(in_points[in_len - 1], vec_mul(v_end_norm_dir, -half_width));
    }

    *num_vertices = vert_idx;
    *num_indices = ind_idx;
}

#define PI 3.141592653
#define FULL_CIRCLE_RADIANS (2*PI)
void points_around_circle(float radius, float start_angle, size_t num_points, Vec2* out_points) {

    double step = FULL_CIRCLE_RADIANS / (double)num_points;

    Vec2 point;
    point.x = cos(start_angle);
    point.y = sin(start_angle);

    size_t point_idx = 0;

    for (size_t i = 0; i < num_points; ++i) {
        out_points[point_idx++] = vec_mul(point, radius);
        point = vec_rot(point, step);
    }
}

#define MAX_VERTICES 100
#define NUM_POINTS 6


int main(int argc, char **argv) {

    int width = 0;
    int height = 0;

    Vec2 points[NUM_POINTS];
    const float radius = 0.1;
    const float start_angle = (2*PI)/NUM_POINTS;
    points_around_circle(radius, start_angle, NUM_POINTS, points);

    Vec2 vertices[MAX_VERTICES];
    size_t num_vertices = 0;

    uint16_t indices[MAX_VERTICES];
    size_t num_indices = 0;

    const bool closed = true;
    float stroke_width = 0.03f;
    polyline(points, NUM_POINTS, stroke_width, vertices, &num_vertices, indices, &num_indices, MAX_VERTICES, closed);

    printf("num_indices: %lu\n", num_indices);

    float point_data[5*MAX_VERTICES];

    printf("output:\n");
    for (size_t i = 0; i < num_vertices; ++i) {
        vec_print(vertices[i]);

        float *point = &point_data[i*5];
        point[0] = vertices[i].x;
        point[1] = vertices[i].y;
        point[2] = 1.0f;
        point[3] = 0.0f;
        point[4] = 1.0f;
    }

    ShipInstance ship_instances[] = {
	{ .offset = { 0.0f, 0.0f }, .color = { 1.0f, 0.0f, 1.0f, 1.0f } },	
	{ .offset = { 0.6f, 0.0f }, .color = { 0.0f, 1.0f, 1.0f, 1.0f } },	
    };

    const size_t num_ship_instances = sizeof(ship_instances) / sizeof(ShipInstance);

    WGPUInstanceDescriptor instance_desc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    instance_desc.nextInChain = NULL;

    WGPUInstance instance = wgpuCreateInstance(&instance_desc);
    CHECK(instance);

    CHECK(glfwInit());

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    GLFWwindow *window = glfwCreateWindow(640, 480, "Learn WebGPU", NULL, NULL);
    CHECK(window);

    glfwGetFramebufferSize(window, &width, &height);

    WGPUSurface surface = create_surface(instance, window);
    CHECK(surface);


    WGPURequestAdapterOptions adapter_options = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    adapter_options.powerPreference = WGPUPowerPreference_HighPerformance;
    adapter_options.compatibleSurface = surface;

    WGPUAdapter adapter = get_adapter(instance, adapter_options);

    WGPUAdapterInfo adapter_info = WGPU_ADAPTER_INFO_INIT;
    wgpuAdapterGetInfo(adapter, &adapter_info);

    printf("Device: %.*s\n", (int)adapter_info.device.length, adapter_info.device.data);

    wgpuAdapterInfoFreeMembers(adapter_info);

    WGPUDevice device = get_device(instance, adapter);
    CHECK(device);

    WGPUSurfaceCapabilities surface_caps = WGPU_SURFACE_CAPABILITIES_INIT;
    WGPUStatus cap_status = wgpuSurfaceGetCapabilities(surface, adapter, &surface_caps);
    CHECK(WGPUStatus_Success == cap_status);

    WGPUSurfaceConfiguration surface_config = WGPU_SURFACE_CONFIGURATION_INIT;
    surface_config.width = width;
    surface_config.height = height;
    surface_config.device = device;
    surface_config.format = surface_caps.formats[0];
    surface_config.presentMode = WGPUPresentMode_Fifo;
    surface_config.alphaMode = WGPUCompositeAlphaMode_Auto;
    wgpuSurfaceConfigure(surface, &surface_config);

    wgpuSurfaceCapabilitiesFreeMembers(surface_caps);
    wgpuAdapterRelease(adapter);


    WGPUQueue queue = wgpuDeviceGetQueue(device);

    //const float point_data[] = {
    //    // x,   y,     r,   g,   b
    //    -0.5, -0.5,   1.0, 0.0, 0.0,
    //    +0.5, -0.5,   0.0, 1.0, 0.0,
    //    +0.5, +0.5,   0.0, 0.0, 1.0,
    //    -0.5, +0.5,   1.0, 1.0, 0.0
    //};

    //const uint16_t index_data[] = {
    //    0, 1, 2,
    //    0, 2, 3
    //};

    //const size_t index_count = sizeof(index_data) / sizeof(index_data[0]);

    const size_t point_elems = 2;

    const size_t stride_count = 5;

    WGPUBufferDescriptor point_buf_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
    //point_buf_desc.size = sizeof(point_data);
    point_buf_desc.size = 5*sizeof(float)*num_vertices;
    point_buf_desc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Vertex;
    WGPUBuffer point_buf = wgpuDeviceCreateBuffer(device, &point_buf_desc);
    wgpuQueueWriteBuffer(queue, point_buf, 0, point_data, point_buf_desc.size);

    WGPUBufferDescriptor index_buf_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
    // TODO: ensure size if a multiple of 4
    //index_buf_desc.size = sizeof(index_data);
    index_buf_desc.size = num_indices*sizeof(indices[0]);
    index_buf_desc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Index;
    WGPUBuffer index_buf = wgpuDeviceCreateBuffer(device, &index_buf_desc);
    wgpuQueueWriteBuffer(queue, index_buf, 0, indices, index_buf_desc.size);

    WGPUBufferDescriptor instance_buf_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
    instance_buf_desc.size = sizeof(ship_instances);
    instance_buf_desc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Vertex;
    WGPUBuffer instance_buf = wgpuDeviceCreateBuffer(device, &instance_buf_desc);
    wgpuQueueWriteBuffer(queue, instance_buf, 0, ship_instances, instance_buf_desc.size);

    WGPUBufferDescriptor uniform_buf_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
    uniform_buf_desc.size = sizeof(MyUniforms);
    uniform_buf_desc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_Uniform;
    WGPUBuffer uniform_buf = wgpuDeviceCreateBuffer(device, &uniform_buf_desc);

    MyUniforms uniforms = {0};
    uniforms.time = 1.0f;
    uniforms.window_width = width;
    uniforms.window_height = height;
    wgpuQueueWriteBuffer(queue, uniform_buf, 0, &uniforms, sizeof(uniforms));

    WGPUVertexAttribute position_attrib = WGPU_VERTEX_ATTRIBUTE_INIT;
    position_attrib.shaderLocation = 0;
    position_attrib.format = WGPUVertexFormat_Float32x2;
    position_attrib.offset = 0;

    WGPUVertexAttribute color_attrib = WGPU_VERTEX_ATTRIBUTE_INIT;
    color_attrib.shaderLocation = 1;
    color_attrib.format = WGPUVertexFormat_Float32x3;
    color_attrib.offset = point_elems * sizeof(point_data[0]);

    WGPUVertexAttribute vertex_attribs[] = {
        position_attrib,
        color_attrib,
    };

    WGPUVertexBufferLayout vertex_buf_layout = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
    vertex_buf_layout.attributeCount = sizeof(vertex_attribs) / sizeof(WGPUVertexAttribute);
    vertex_buf_layout.attributes = vertex_attribs;
    vertex_buf_layout.arrayStride = stride_count * sizeof(point_data[0]);
    vertex_buf_layout.stepMode = WGPUVertexStepMode_Vertex;



    WGPUVertexAttribute instance_offset_attrib = WGPU_VERTEX_ATTRIBUTE_INIT;
    instance_offset_attrib.shaderLocation = 2;
    instance_offset_attrib.format = WGPUVertexFormat_Float32x2;
    instance_offset_attrib.offset = 0;

    WGPUVertexAttribute instance_color_attrib = WGPU_VERTEX_ATTRIBUTE_INIT;
    instance_color_attrib.shaderLocation = 3;
    instance_color_attrib.format = WGPUVertexFormat_Float32x4;
    instance_color_attrib.offset = 2 * sizeof(ship_instances[0].offset[0]);

    WGPUVertexAttribute instance_attribs[] = {
        instance_offset_attrib,
	instance_color_attrib,
    };

    WGPUVertexBufferLayout instance_buf_layout = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
    instance_buf_layout.attributeCount = sizeof(instance_attribs) / sizeof(WGPUVertexAttribute);
    instance_buf_layout.attributes = instance_attribs;
    instance_buf_layout.arrayStride = sizeof(ShipInstance);
    instance_buf_layout.stepMode = WGPUVertexStepMode_Instance;


    WGPUVertexBufferLayout vertex_buf_layouts[] = {
        vertex_buf_layout,
	instance_buf_layout,
    };




    WGPUShaderSourceWGSL wgsl_desc = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgsl_desc.code = to_wgpu_string_view(GEN_SHADER_SOURCE);

    WGPUShaderModuleDescriptor module_desc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    module_desc.nextInChain = &wgsl_desc.chain;
    WGPUShaderModule shader_module = wgpuDeviceCreateShaderModule(device, &module_desc);





    WGPUBindGroupLayoutEntry bind_group_layout_entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
    bind_group_layout_entry.binding = 0;
    bind_group_layout_entry.visibility = WGPUShaderStage_Vertex;
    bind_group_layout_entry.buffer.type = WGPUBufferBindingType_Uniform;
    bind_group_layout_entry.buffer.minBindingSize = uniform_buf_desc.size;


    WGPUBindGroupLayoutDescriptor bind_group_layout_desc = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    bind_group_layout_desc.nextInChain = NULL;
    bind_group_layout_desc.entryCount = 1;
    bind_group_layout_desc.entries = &bind_group_layout_entry;
    WGPUBindGroupLayout bind_group_layout = wgpuDeviceCreateBindGroupLayout(device, &bind_group_layout_desc);

    WGPUPipelineLayoutDescriptor pipeline_layout_desc = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    pipeline_layout_desc.nextInChain = NULL;
    pipeline_layout_desc.bindGroupLayoutCount = 1;
    pipeline_layout_desc.bindGroupLayouts = &bind_group_layout;
    WGPUPipelineLayout pipeline_layout = wgpuDeviceCreatePipelineLayout(device, &pipeline_layout_desc);


    WGPUBindGroupEntry bind_group_entry = WGPU_BIND_GROUP_ENTRY_INIT;
    bind_group_entry.binding = 0;
    bind_group_entry.buffer = uniform_buf;
    bind_group_entry.offset = 0;
    bind_group_entry.size = uniform_buf_desc.size;

    WGPUBindGroupDescriptor bind_group_desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    bind_group_desc.layout = bind_group_layout;
    bind_group_desc.entryCount = 1;
    bind_group_desc.entries = &bind_group_entry;
    WGPUBindGroup bind_group = wgpuDeviceCreateBindGroup(device, &bind_group_desc);
 







    WGPURenderPipelineDescriptor pipeline_desc = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    pipeline_desc.vertex.module = shader_module;
    pipeline_desc.vertex.entryPoint = to_wgpu_string_view("vs_main");
    pipeline_desc.vertex.bufferCount = sizeof(vertex_buf_layouts) / sizeof(WGPUVertexBufferLayout);
    pipeline_desc.vertex.buffers = vertex_buf_layouts;
    pipeline_desc.layout = pipeline_layout;


    WGPUFragmentState fragment_state = WGPU_FRAGMENT_STATE_INIT;
    fragment_state.module = shader_module;
    fragment_state.entryPoint = to_wgpu_string_view("fs_main");

    WGPUColorTargetState color_target = WGPU_COLOR_TARGET_STATE_INIT;
    color_target.format = surface_config.format;
    WGPUBlendState blend_state = WGPU_BLEND_STATE_INIT;
    color_target.blend = &blend_state;

    fragment_state.targetCount = 1;
    fragment_state.targets = &color_target;

    pipeline_desc.fragment = &fragment_state;


    WGPURenderPipeline render_pipeline = wgpuDeviceCreateRenderPipeline(device, &pipeline_desc); 


    float red = 0.0;
    float step = 0.01;
    float speed = 0.05;
    bool needs_reconfigure = false;
    //float rotangle = 0.0;
    //const float rotstep = 0.1;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        GLFWgamepadstate gamepad_state = {0};

        if (glfwGetGamepadState(GLFW_JOYSTICK_1, &gamepad_state)) {
            if (fabs(gamepad_state.axes[0]) > 0.1) {
                ship_instances[0].offset[0] += (speed * gamepad_state.axes[0]);
            }

            if (fabs(gamepad_state.axes[1]) > 0.1) {
                ship_instances[0].offset[1] -= (speed * gamepad_state.axes[1]);
            }

            if (fabs(gamepad_state.axes[2]) > 0.1) {
                ship_instances[1].offset[0] += (speed * gamepad_state.axes[2]);
            }

            if (fabs(gamepad_state.axes[3]) > 0.1) {
                ship_instances[1].offset[1] -= (speed * gamepad_state.axes[3]);
            }
        }
	
        wgpuQueueWriteBuffer(queue, instance_buf, 0, ship_instances, instance_buf_desc.size);

        //for (size_t i = 0; i < vertex_count; ++i) {
        //    const size_t idx = i*2;
        //    float x = vertex_data_init[idx];
        //    float y = vertex_data_init[idx+1];

        //    vertex_data[idx] = x*cosf(rotangle) - y*sinf(rotangle);
        //    vertex_data[idx+1] = x*sinf(rotangle) + y*cosf(rotangle);
        //}

        //wgpuQueueWriteBuffer(queue, point_buf, 0, point_data, point_buf_desc.size);

        glfwGetFramebufferSize(window, &width, &height);

        if (surface_config.width != width || surface_config.height != height || needs_reconfigure) {
            needs_reconfigure = false;
            surface_config.width = width;
            surface_config.height = height;
            wgpuSurfaceConfigure(surface, &surface_config);
        }

        uniforms.time = glfwGetTime();
        uniforms.window_width = width;
        uniforms.window_height = height;
        wgpuQueueWriteBuffer(queue, uniform_buf, 0, &uniforms, sizeof(uniforms));

        WGPUSurfaceTexture surface_tex = WGPU_SURFACE_TEXTURE_INIT;
        wgpuSurfaceGetCurrentTexture(surface, &surface_tex);

        switch (surface_tex.status) {
            case WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal:
            case WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal:
                break;
            case WGPUSurfaceGetCurrentTextureStatus_Outdated:
                needs_reconfigure = true;
                continue;
            case WGPUSurfaceGetCurrentTextureStatus_Timeout:
                continue;
            default:
                CHECK(NULL);
                break;
        }

        WGPUTextureViewDescriptor tex_view_desc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
        tex_view_desc.label = to_wgpu_string_view("Surface texture view");
        tex_view_desc.dimension = WGPUTextureViewDimension_2D;

        WGPUTextureView tex_view = wgpuTextureCreateView(surface_tex.texture, &tex_view_desc);

        WGPURenderPassColorAttachment color_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        color_attachment.view = tex_view;
        color_attachment.loadOp = WGPULoadOp_Clear;
        color_attachment.storeOp = WGPUStoreOp_Store;
        red += step;
        if (red > 1.0 || red < 0.0) {
            step *= -1.0;
        }
        //color_attachment.clearValue = (WGPUColor) { red, 0.0, 1.0, 1.0 };
        color_attachment.clearValue = (WGPUColor) { 0.05, 0.05, 0.05, 1.0 };

        WGPURenderPassDescriptor render_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        render_pass_desc.colorAttachmentCount = 1;
        render_pass_desc.colorAttachments = &color_attachment;

        WGPUCommandEncoderDescriptor enc_desc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
        WGPUCommandEncoder render_encoder = wgpuDeviceCreateCommandEncoder(device, &enc_desc);
        WGPURenderPassEncoder render_pass = wgpuCommandEncoderBeginRenderPass(render_encoder, &render_pass_desc);

        wgpuRenderPassEncoderSetPipeline(render_pass, render_pipeline);

        wgpuRenderPassEncoderSetVertexBuffer(render_pass, 0, point_buf, 0, wgpuBufferGetSize(point_buf));

        wgpuRenderPassEncoderSetIndexBuffer(render_pass, index_buf, WGPUIndexFormat_Uint16, 0, wgpuBufferGetSize(index_buf));

        wgpuRenderPassEncoderSetBindGroup(render_pass, 0, bind_group, 0, NULL);

        wgpuRenderPassEncoderSetVertexBuffer(render_pass, 1, instance_buf, 0, wgpuBufferGetSize(instance_buf));

        wgpuRenderPassEncoderDrawIndexed(render_pass, num_indices, num_ship_instances, 0, 0, 0);

        wgpuRenderPassEncoderEnd(render_pass);
        wgpuRenderPassEncoderRelease(render_pass);

        WGPUCommandBufferDescriptor cmd_buf_desc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
        WGPUCommandBuffer render_cmd_buf = wgpuCommandEncoderFinish(render_encoder, &cmd_buf_desc);

        wgpuQueueSubmit(queue, 1, &render_cmd_buf);

        wgpuCommandBufferRelease(render_cmd_buf);
        wgpuCommandEncoderRelease(render_encoder);

        wgpuSurfacePresent(surface);

        wgpuTextureViewRelease(tex_view);
        wgpuTextureRelease(surface_tex.texture);
    }
 
    wgpuBufferRelease(point_buf);
    wgpuBufferRelease(index_buf);
    wgpuBufferRelease(uniform_buf);

    wgpuSurfaceUnconfigure(surface);
    wgpuSurfaceRelease(surface);

    glfwDestroyWindow(window);
    glfwTerminate();

    wgpuPipelineLayoutRelease(pipeline_layout);
    wgpuBindGroupLayoutRelease(bind_group_layout);
    wgpuBindGroupRelease(bind_group);

    wgpuShaderModuleRelease(shader_module);
    wgpuRenderPipelineRelease(render_pipeline);
    wgpuQueueRelease(queue);
    wgpuDeviceRelease(device);
    wgpuInstanceRelease(instance);

    return 0;
}
