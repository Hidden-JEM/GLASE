/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* GLFW integration example. Run with --check to verify rendered pixels. */
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#undef GLAD_GL_IMPLEMENTATION

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool clay_failed;

static void report_clay_error(Clay_ErrorData error)
{
    fprintf(stderr, "Clay: %.*s\n", error.errorText.length, error.errorText.chars);
    clay_failed = true;
}

static Clay_RenderCommandArray layout_ui(Clay_Dimensions size)
{
    Clay_SetLayoutDimensions(size);
    Clay_BeginLayout();
    CLAY({
        .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
            .padding = CLAY_PADDING_ALL(24),
            .childGap = 12,
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        }
    }) {
        CLAY({
            .layout.sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(52) },
            .backgroundColor = { 51, 98, 184, 255 }
        }) {}
        CLAY({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .childGap = 12
            }
        }) {
            CLAY({
                .layout.sizing = { CLAY_SIZING_PERCENT(0.30f), CLAY_SIZING_GROW(0) },
                .backgroundColor = { 42, 126, 112, 255 }
            }) {}
            CLAY({
                .layout.sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .backgroundColor = { 222, 166, 72, 255 }
            }) {}
        }
    }
    return Clay_EndLayout();
}

static bool matches_pixel(int x, int y, int red, int green, int blue)
{
    unsigned char pixel[4];
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    return abs(pixel[0] - red) <= 2 && abs(pixel[1] - green) <= 2 &&
           abs(pixel[2] - blue) <= 2;
}

static bool draw_frame(GLFWwindow *window, const Glase_Renderer *renderer,
                       bool check, float layout_scale)
{
    int width, height, framebuffer_width, framebuffer_height;
    glfwGetWindowSize(window, &width, &height);
    glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
    if (width <= 0 || height <= 0 || framebuffer_width <= 0 || framebuffer_height <= 0)
        return !check;

    Clay_Dimensions size = { width * layout_scale, height * layout_scale };
    Clay_RenderCommandArray commands = layout_ui(size);

    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* The host keeps a scissor box active across the UI draw. */
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 12, 12);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    glScissor(12, 0, 12, 12);
    glase_draw(renderer, commands, size, framebuffer_width, framebuffer_height);
    glClearColor(0, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);

    if (check) {
        int header_y = framebuffer_height - 1 -
                       (int)(40 * framebuffer_height / size.height);
        int body_y = framebuffer_height / 2;
        if (!matches_pixel(6, 6, 255, 0, 0) ||
            !matches_pixel(18, 6, 0, 0, 255) ||
            !matches_pixel(framebuffer_width / 2, header_y, 51, 98, 184) ||
            !matches_pixel(framebuffer_width / 5, body_y, 42, 126, 112) ||
            !matches_pixel(framebuffer_width / 2, body_y, 222, 166, 72) ||
            glGetError() != GL_NO_ERROR) {
            fprintf(stderr, "GLASE frame check failed at %dx%d.\n", width, height);
            return false;
        }
    }

    glfwSwapBuffers(window);
    return !clay_failed;
}

static void report_glfw_error(int code, const char *message)
{
    fprintf(stderr, "GLFW error %d: %s\n", code, message);
}

int main(int argc, char **argv)
{
    bool check = argc == 2 && strcmp(argv[1], "--check") == 0;
    glfwSetErrorCallback(report_glfw_error);
    if (!glfwInit())
        return EXIT_FAILURE;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    GLFWwindow *window = glfwCreateWindow(960, 540, "GLASE - Clay layout", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;
    Glase_Renderer renderer = {0};
    void *clay_memory = NULL;
    char error[1024];

    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress)) {
        fprintf(stderr, "Could not load OpenGL with GLAD.\n");
        goto cleanup;
    }
    if (!glase_init(&renderer, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        goto cleanup;
    }
    glfwSwapInterval(check ? 0 : 1);

    uint32_t capacity = Clay_MinMemorySize();
    clay_memory = malloc(capacity);
    if (!clay_memory) {
        fprintf(stderr, "Could not allocate Clay arena.\n");
        goto cleanup;
    }
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, clay_memory),
                    (Clay_Dimensions){ 960, 540 },
                    (Clay_ErrorHandler){ .errorHandlerFunction = report_clay_error });

    if (check) {
        glfwPollEvents();
        if (!draw_frame(window, &renderer, true, 1.0f))
            goto cleanup;
        glfwSetWindowSize(window, 640, 400);
        double deadline = glfwGetTime() + 2;
        int width, height;
        do {
            glfwPollEvents();
            glfwGetWindowSize(window, &width, &height);
            if (width == 640 && height == 400)
                break;
            glfwWaitEventsTimeout(0.01);
        } while (glfwGetTime() < deadline);

        if (width != 640 || height != 400) {
            fprintf(stderr, "The demo window did not resize.\n");
            goto cleanup;
        }
        if (!draw_frame(window, &renderer, true, 1.0f) ||
            !draw_frame(window, &renderer, true, 0.5f))
            goto cleanup;
        puts("GLASE frame checks passed on first draw, after resize, and with scaled layout.");
    } else {
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            if (!draw_frame(window, &renderer, false, 1.0f))
                goto cleanup;
        }
    }
    result = EXIT_SUCCESS;

cleanup:
    free(clay_memory);
    glase_destroy(&renderer);
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
