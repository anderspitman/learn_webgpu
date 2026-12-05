#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "renderer.h"


int main(int argc, char **argv) {

    State state;
    State* s = &state;

    s->width = 0;
    s->height = 0;  


    CHECK(glfwInit());

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    GLFWwindow *window = glfwCreateWindow(640, 480, "Learn WebGPU", NULL, NULL);
    CHECK(window);

    glfwGetFramebufferSize(window, &s->width, &s->height);

    Renderer* r = renderer_create(s, window);

    float speed = 0.05;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        GLFWgamepadstate gamepad_state = {0};

        if (glfwGetGamepadState(GLFW_JOYSTICK_1, &gamepad_state)) {
            if (fabs(gamepad_state.axes[0]) > 0.1) {
                r->ship_instances[0].offset[0] += (speed * gamepad_state.axes[0]);
            }

            if (fabs(gamepad_state.axes[1]) > 0.1) {
                r->ship_instances[0].offset[1] -= (speed * gamepad_state.axes[1]);
            }

            if (fabs(gamepad_state.axes[2]) > 0.1) {
                r->ship_instances[1].offset[0] += (speed * gamepad_state.axes[2]);
            }

            if (fabs(gamepad_state.axes[3]) > 0.1) {
                r->ship_instances[1].offset[1] -= (speed * gamepad_state.axes[3]);
            }
        }
	
        glfwGetFramebufferSize(window, &s->width, &s->height);

        r->uniforms.time = glfwGetTime();

        renderer_render(r, s);
    }

    renderer_destroy(r);
 

    glfwDestroyWindow(window);
    glfwTerminate(); 

    return 0;
}
