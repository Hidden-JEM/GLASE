/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#undef GLAD_GL_IMPLEMENTATION

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

static bool layout_failed;

static void report_clay_error(Clay_ErrorData error)
{
    fprintf(stderr, "Clay: %.*s\n", (int)error.errorText.length, error.errorText.chars);
    layout_failed = true;
}

static bool draw_frame(GLFWwindow *window, const Glase_Renderer *renderer,
                       bool check, float layout_scale)
{
    int width, height, pixel_width, pixel_height;
    glfwGetWindowSize(window, &width, &height);
    glfwGetFramebufferSize(window, &pixel_width, &pixel_height);
    if (pixel_width <= 0 || pixel_height <= 0)
        return !check;
    Clay_Dimensions size = {width * layout_scale, height * layout_scale};
    Clay_SetLayoutDimensions(size);
    Clay_BeginLayout();
    CLAY({
        .layout = {
            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
            .padding = CLAY_PADDING_ALL(24),
            .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 16
        },
        .backgroundColor = {16, 22, 30, 255}
    }) {
        CLAY_TEXT(CLAY_STRING("GLASE system font"), CLAY_TEXT_CONFIG({
            .fontSize = 26, .textColor = {240, 244, 248, 255}
        }));
        CLAY({
            .id = CLAY_ID("ClippedText"),
            .layout = {
                .sizing = {CLAY_SIZING_FIXED(160), CLAY_SIZING_FIXED(46)},
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .clip = {.vertical = true},
            .backgroundColor = {24, 33, 45, 255}
        }) {
            CLAY({
                .layout.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}
            }) {
                CLAY_TEXT(CLAY_STRING("Wrapped text uses the installed system font."),
                          CLAY_TEXT_CONFIG({
                              .fontSize = 18, .textColor = {240, 244, 248, 255}
                          }));
            }
        }
        CLAY_TEXT(CLAY_STRING("Caf\xc3\xa9  \xc3\x85ngstr\xc3\xb6m"),
                  CLAY_TEXT_CONFIG({
                      .fontSize = 18, .textColor = {109, 224, 195, 255}
                  }));
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glase_draw(renderer, commands, size, pixel_width, pixel_height);

    if (check) {
        int text_lines = 0;
        for (int i = 0; i < commands.length; ++i)
            if (commands.internalArray[i].commandType == CLAY_RENDER_COMMAND_TYPE_TEXT)
                ++text_lines;
        /* Look for glyph coverage inside the first label without depending
         * on the exact shape selected by the operating system.
         */
        bool found_ink = false;
        for (int y = 25; y < 49 && !found_ink; ++y) {
            for (int x = 25; x < 75 && !found_ink; ++x) {
                unsigned char pixel[4];
                glReadPixels((int)(x * pixel_width / size.width),
                             pixel_height - 1 - (int)(y * pixel_height / size.height),
                             1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
                found_ink = pixel[0] > 128;
            }
        }
        Clay_ElementData clip = Clay_GetElementData(CLAY_ID("ClippedText"));
        int bottom = (int)(clip.boundingBox.y + clip.boundingBox.height);
        bool clean_clip = clip.found;
        for (int y = bottom + 2; y < bottom + 10 && clean_clip; ++y) {
            for (int x = 25; x < 160 && clean_clip; ++x) {
                unsigned char pixel[4];
                glReadPixels((int)(x * pixel_width / size.width),
                             pixel_height - 1 - (int)(y * pixel_height / size.height),
                             1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
                clean_clip = pixel[0] <= 20;
            }
        }
        if (text_lines < 4 || !found_ink || !clean_clip || glGetError() != GL_NO_ERROR)
            return false;
    }
    glfwSwapBuffers(window);
    return !layout_failed;
}

static bool check_atlas_upload(Glase_Renderer *renderer, char *error, int capacity)
{
    GLuint texture = 0, buffer = 0;
    glGenTextures(1, &texture);
    glGenBuffers(1, &buffer);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 17);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 2);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 3);
    bool loaded = glase_use_system_font(renderer, error, capacity);

    GLint active, bound_texture, bound_buffer, alignment, row_length, pixels, rows;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &bound_buffer);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row_length);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &pixels);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &rows);
    bool restored = active == GL_TEXTURE3 && (GLuint)bound_texture == texture &&
                    (GLuint)bound_buffer == buffer && alignment == 8 &&
                    row_length == 17 && pixels == 2 && rows == 3;

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glDeleteTextures(1, &texture);
    glDeleteBuffers(1, &buffer);
    glActiveTexture(GL_TEXTURE0);
    if (loaded && !restored)
        snprintf(error, (size_t)capacity, "System font upload changed the host's OpenGL state.");
    return loaded && restored;
}

int main(int argc, char **argv)
{
    bool check = argc == 2 && strcmp(argv[1], "--check") == 0;
    if (argc != 1 && !check) {
        fprintf(stderr, "Usage: %s [--check]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!glfwInit())
        return EXIT_FAILURE;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow *window = glfwCreateWindow(720, 420, "GLASE system font", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;
    Glase_Renderer renderer = {0};
    void *arena = NULL;
    char error[512];
    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress))
        goto cleanup;
    glfwSwapInterval(check ? 0 : 1);
    if (!glase_init(&renderer, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        goto cleanup;
    }
    uint32_t capacity = Clay_MinMemorySize();
    arena = malloc(capacity);
    if (!arena)
        goto cleanup;
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, arena),
                    (Clay_Dimensions){720, 420},
                    (Clay_ErrorHandler){.errorHandlerFunction = report_clay_error});
    bool font_ready = check ? check_atlas_upload(&renderer, error, sizeof(error)) :
                              glase_use_system_font(&renderer, error, sizeof(error));
    if (!font_ready) {
        fprintf(stderr, "%s\n", error);
        goto cleanup;
    }

    if (check) {
        unsigned int texture = renderer.fonts[0].texture;
        if (!glase_use_system_font(&renderer, error, sizeof(error)) ||
            renderer.fonts[0].texture != texture ||
            !draw_frame(window, &renderer, true, 1.0f) ||
            !draw_frame(window, &renderer, true, 0.5f)) {
            fprintf(stderr, "System font render check failed.\n");
            goto cleanup;
        }
        glase_destroy(&renderer);
        if (glIsTexture(texture)) {
            fprintf(stderr, "System font texture was not released.\n");
            goto cleanup;
        }
        puts("System font, wrapping, clipping, scaling, and atlas state checks passed.");
    } else {
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            if (!draw_frame(window, &renderer, false, 1.0f))
                goto cleanup;
        }
    }
    result = EXIT_SUCCESS;

cleanup:
    glase_destroy(&renderer);
    Clay_SetCurrentContext(NULL);
    free(arena);
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
