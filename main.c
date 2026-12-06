#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_X11
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "hexaguns.h"
#include "renderer.h"

State* state_create() {
    State* s = malloc(sizeof(State));
    s->num_ships = 4;
    s->ships = malloc(s->num_ships*sizeof(Ship));

    s->width = 0;
    s->height = 0;
    
    for (size_t i = 0; i < s->num_ships; ++i) {
        s->ships[i].speed = 0.05f;
        s->ships[i].x = 0.3f * (float)i;
        s->ships[i].y = 0.0;
        s->ships[i].vx = 0.0;
        s->ships[i].vy = 0.0;

        if (i > 1) {
            s->ships[i].y = 0.1f * (float)i;
            s->ships[i].vy = 0.2f;
        }
    }

    return s;
}

void ai(State* s) {
    for (size_t i = 0; i < s->num_ships; ++i) {
        Ship* ship = &s->ships[i];

        if (i > 1) {
            if (ship->y > 0.8 || ship->y < -0.8) {
                ship->vy *= -1.0f;
            }
        }
    }
}

void physics(State* s) {
    for (size_t i = 0; i < s->num_ships; ++i) {
        Ship* ship = &s->ships[i];

        if (fabs(ship->vx) > 0.1f) {
            ship->x += ship->vx * ship->speed;
        }
        if (fabs(ship->vy) > 0.1f) {
            ship->y += ship->vy * ship->speed;
        }
    }
}


int main(int argc, char **argv) {

    State* s = state_create();

    CHECK(glfwInit());

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    GLFWwindow *window = glfwCreateWindow(640, 480, "Learn WebGPU", NULL, NULL);
    CHECK(window);

    glfwGetFramebufferSize(window, &s->width, &s->height);

    Renderer* r = renderer_create(s, window);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        GLFWgamepadstate gamepad_state = {0};

        if (glfwGetGamepadState(GLFW_JOYSTICK_1, &gamepad_state)) {
            s->ships[0].vx = gamepad_state.axes[0];
            s->ships[0].vy = -gamepad_state.axes[1];
            s->ships[1].vx = gamepad_state.axes[2];
            s->ships[1].vy = -gamepad_state.axes[3];
        }

        ai(s);
        physics(s);
	
        glfwGetFramebufferSize(window, &s->width, &s->height);

        s->time = glfwGetTime();

        renderer_render(r, s);
    }

    renderer_destroy(r);
 

    glfwDestroyWindow(window);
    glfwTerminate(); 

    return 0;
}
