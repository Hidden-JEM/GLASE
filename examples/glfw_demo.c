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

#include "demo_font.h"

static bool clay_failed;
static Clay_Vector2 scroll_delta;
static Glase_Image demo_image;

static Glase_Image create_demo_image(void)
{
    /* Upload the top row first, matching the descriptor's v0 = 0. */
    const unsigned char pixels[] = {
        255, 0, 0, 255,  0, 255, 0, 255,
        0, 0, 255, 255,  255, 255, 255, 128
    };
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
    return (Glase_Image){texture, 0, 0, 1, 1};
}

static void scroll_window(GLFWwindow *window, double x, double y)
{
    (void)window;
    scroll_delta.x += (float)x;
    scroll_delta.y += (float)y;
}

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
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(52) },
                .padding.left = 24,
                .childAlignment.y = CLAY_ALIGN_Y_CENTER
            },
            .backgroundColor = { 51, 98, 184, 255 },
            .cornerRadius = { .topLeft = 18, .topRight = 10, .bottomRight = 14 },
            .border = {
                .color = { 122, 173, 255, 255 },
                .width = { .left = 5, .right = 10, .top = 3, .bottom = 7 }
            }
        }) {
            CLAY_TEXT(CLAY_STRING("GLASE TEXT"), CLAY_TEXT_CONFIG({
                .fontSize = 20,
                .textColor = {255, 255, 255, 255}
            }));
        }
        CLAY({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .childGap = 12
            }
        }) {
            CLAY({
                .layout = {
                    .sizing = { CLAY_SIZING_PERCENT(0.30f), CLAY_SIZING_GROW(0) },
                    .padding = CLAY_PADDING_ALL(12)
                },
                .backgroundColor = { 42, 126, 112, 255 }
            }) {
                CLAY({
                    .layout.sizing = { CLAY_SIZING_FIXED(56), CLAY_SIZING_FIXED(56) },
                    .cornerRadius = CLAY_CORNER_RADIUS(8),
                    .image = { .imageData = &demo_image }
                }) {}
            }
            CLAY({
                .id = CLAY_ID("ScrollablePanel"),
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .layoutDirection = CLAY_TOP_TO_BOTTOM
                },
                .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() }
            }) {
                for (int i = 0; i < 20; ++i) {
                    Clay_Color color = i % 2 ? (Clay_Color){ 167, 103, 51, 255 }
                                             : (Clay_Color){ 222, 166, 72, 255 };
                    CLAY({
                        .layout.sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(48) },
                        .backgroundColor = color
                    }) {}
                }
            }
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

static bool check_nested_clips(const Glase_Renderer *renderer, int width, int height)
{
    Clay_RenderCommand commands[] = {
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
          .boundingBox = {10, 10, 50, 50}, .renderData.clip = {true, true} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
          .boundingBox = {30, 25, 50, 5}, .renderData.clip = {true, false} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
          .boundingBox = {0, 0, 100, 100}, .renderData.rectangle.backgroundColor = {255, 0, 0, 255} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
          .boundingBox = {0, 40, 100, 30}, .renderData.rectangle.backgroundColor = {0, 255, 0, 255} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
          .boundingBox = {70, 70, 30, 30}, .renderData.rectangle.backgroundColor = {0, 0, 255, 255} }
    };
    int count = (int)(sizeof(commands) / sizeof(commands[0]));
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glase_draw(renderer, (Clay_RenderCommandArray){ count, count, commands },
               (Clay_Dimensions){100, 100}, width, height);
    return !glIsEnabled(GL_SCISSOR_TEST) &&
           matches_pixel(width * 4 / 10, height * 8 / 10, 255, 0, 0) &&
           matches_pixel(width * 2 / 10, height * 8 / 10, 0, 0, 0) &&
           matches_pixel(width * 7 / 10, height * 8 / 10, 0, 0, 0) &&
           matches_pixel(width * 2 / 10, height / 2, 0, 255, 0) &&
           matches_pixel(width * 2 / 10, height * 35 / 100, 0, 0, 0) &&
           matches_pixel(width * 8 / 10, height / 5, 0, 0, 255);
}

static bool matches_layout_pixel(int x, int y, int width, int height,
                                  int red, int green, int blue)
{
    return matches_pixel(x * width / 100, height - 1 - y * height / 100,
                         red, green, blue);
}

static bool check_shapes(const Glase_Renderer *renderer, int width, int height)
{
    Clay_RenderCommand commands[] = {
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
          .boundingBox = {0, 0, 100, 77}, .renderData.clip = {false, true} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
          .boundingBox = {20, 20, 60, 60},
          .renderData.rectangle = {
              .backgroundColor = {0, 255, 0, 255}, .cornerRadius = {.topLeft = 18}
          } },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_BORDER,
          .boundingBox = {20, 20, 60, 60},
          .renderData.border = {
              .color = {255, 0, 0, 255}, .cornerRadius = {.topLeft = 18},
              .width = {.left = 4, .right = 12, .top = 8, .bottom = 6}
          } },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END }
    };
    int count = (int)(sizeof(commands) / sizeof(commands[0]));
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glase_draw(renderer, (Clay_RenderCommandArray){ count, count, commands },
               (Clay_Dimensions){100, 100}, width, height);
    return matches_layout_pixel(21, 21, width, height, 0, 0, 0) &&
           matches_layout_pixel(78, 21, width, height, 255, 0, 0) &&
           matches_layout_pixel(22, 50, width, height, 255, 0, 0) &&
           matches_layout_pixel(26, 50, width, height, 0, 255, 0) &&
           matches_layout_pixel(70, 50, width, height, 255, 0, 0) &&
           matches_layout_pixel(66, 50, width, height, 0, 255, 0) &&
           matches_layout_pixel(50, 25, width, height, 255, 0, 0) &&
           matches_layout_pixel(50, 30, width, height, 0, 255, 0) &&
           matches_layout_pixel(50, 75, width, height, 255, 0, 0) &&
           matches_layout_pixel(50, 78, width, height, 0, 0, 0);
}

static bool check_text(Glase_Renderer *renderer, int width, int height)
{
    /* The string slice deliberately has no trailing NUL. */
    const char letters[] = {'L', ' ', 'E'};
    Clay_StringSlice text = { .length = 3, .chars = letters };
    Clay_TextElementConfig config = { .fontSize = 16, .letterSpacing = 2 };
    Clay_Dimensions measured = glase_measure_text(text, &config, renderer);
    Clay_StringSlice missing = { .length = 2, .chars = "\xc3\xa9" };
    Clay_Dimensions fallback = glase_measure_text(missing, &config, renderer);
    Clay_Dimensions no_renderer = glase_measure_text(text, &config, NULL);
    Clay_Dimensions empty = glase_measure_text((Clay_StringSlice){0}, &config, renderer);
    Clay_StringSlice truncated = {.length = 2, .chars = "\xe2\x82"};
    Clay_StringSlice interrupted = {.length = 3, .chars = "\xe2\x82" "L"};
    Clay_StringSlice replacement = {.length = 4, .chars = "\xef\xbf\xbd" "L"};
    if (measured.width != 38 || measured.height != 18 || fallback.width != 14 ||
        no_renderer.width != 0 || no_renderer.height != 0 || empty.width != 0 ||
        glase_measure_text(truncated, &config, renderer).width != fallback.width ||
        glase_measure_text(interrupted, &config, renderer).width !=
        glase_measure_text(replacement, &config, renderer).width)
        return false;

    const char *restricted[] = {"\xe0\x9f", "\xed\xa0", "\xf0\x8f", "\xf4\x90"};
    for (size_t i = 0; i < sizeof(restricted) / sizeof(restricted[0]); ++i) {
        Clay_StringSlice invalid = {.length = 2, .chars = restricted[i]};
        if (glase_measure_text(invalid, &config, renderer).width != 2 * fallback.width)
            return false;
    }

    Clay_RenderCommand commands[] = {
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
          .boundingBox = {0, 0, 100, 30}, .renderData.clip = {false, true} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_TEXT,
          .boundingBox = {20, 20, 30, 45},
          .renderData.text = {
              .stringContents = {.length = 1, .chars = letters},
              .fontSize = 40, .textColor = {255, 0, 0, 128}
          } },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END }
    };
    int count = (int)(sizeof(commands) / sizeof(commands[0]));
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE1);
    glase_draw(renderer, (Clay_RenderCommandArray){count, count, commands},
               (Clay_Dimensions){100, 100}, width, height);
    GLint active, unit_zero_texture;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &unit_zero_texture);
    return active == GL_TEXTURE1 && unit_zero_texture == 0 &&
           matches_layout_pixel(22, 27, width, height, 128, 0, 0) &&
           matches_layout_pixel(32, 27, width, height, 0, 0, 0) &&
           matches_layout_pixel(22, 32, width, height, 0, 0, 0);
}

static bool check_spaced_layout(const Glase_Renderer *renderer, int width, int height)
{
    const uint16_t spacings[] = {0, 3, 6};
    const float expected_widths[] = {86, 128, 170};
    const Clay_LayoutAlignmentX alignments[] = {CLAY_ALIGN_X_CENTER, CLAY_ALIGN_X_RIGHT};
    for (int alignment = 0; alignment < 2; ++alignment) {
        for (int i = 0; i < 3; ++i) {
            Clay_Dimensions size = {(float)width, (float)height};
            Clay_SetLayoutDimensions(size);
            Clay_BeginLayout();
            CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(200), CLAY_SIZING_FIXED(30)},
                             .childAlignment = {.x = alignments[alignment]}},
                  .clip = {.horizontal = true, .vertical = true}}) {
                CLAY_TEXT(CLAY_STRING("GLASE TEST TEXT"), CLAY_TEXT_CONFIG({
                    .fontSize = 8, .letterSpacing = spacings[i],
                    .textColor = {255, 255, 255, 255}
                }));
            }
            Clay_RenderCommandArray commands = Clay_EndLayout();
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            glase_draw(renderer, commands, size, width, height);
            int text_count = 0;
            for (int j = 0; j < commands.length; ++j) {
                const Clay_RenderCommand *command = &commands.internalArray[j];
                if (command->commandType != CLAY_RENDER_COMMAND_TYPE_TEXT)
                    continue;
                float expected_x = (200 - expected_widths[i]) / (alignment == 0 ? 2 : 1);
                if (command->boundingBox.width != expected_widths[i] ||
                    command->boundingBox.x != expected_x)
                    return false;
                /* The top row of the final T ends one pixel before its advance. */
                int right = (int)(expected_x + expected_widths[i]);
                int row = height - 2 - (int)command->boundingBox.y;
                if (!matches_pixel(right - 2, row, 255, 255, 255) ||
                    !matches_pixel(right - 1, row, 0, 0, 0))
                    return false;
                ++text_count;
            }
            if (clay_failed || text_count != 1)
                return false;
        }
    }
    return true;
}

static bool check_wrapping(Glase_Renderer *renderer, uint16_t spacing, float max_width)
{
    Clay_SetLayoutDimensions((Clay_Dimensions){100, 100});
    Clay_BeginLayout();
    CLAY({ .layout.sizing = { CLAY_SIZING_FIXED(max_width), CLAY_SIZING_GROW(0) } }) {
        CLAY_TEXT(CLAY_STRING("GLASE TEXT"), CLAY_TEXT_CONFIG({
            .fontSize = 8, .letterSpacing = spacing, .textColor = {255, 255, 255, 255}
        }));
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    int lines = 0;
    for (int i = 0; i < commands.length; ++i) {
        const Clay_RenderCommand *command = &commands.internalArray[i];
        if (command->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
            if (command->boundingBox.width > max_width)
                return false;
            if (spacing) {
                Clay_TextElementConfig config = {.fontSize = 8, .letterSpacing = spacing};
                float advance = glase_measure_text(command->renderData.text.stringContents,
                                                   &config, renderer).width - spacing;
                if (command->boundingBox.width != advance)
                    printf("Clay wrapped line %d: box %.0f px, glyph advance %.0f px.\n",
                           lines + 1, command->boundingBox.width, advance);
            }
            ++lines;
        }
    }
    return !clay_failed && lines == 2;
}

static bool check_duplicate_init(Glase_Renderer *renderer)
{
    GLuint program = renderer->program;
    GLuint vertex_array = renderer->vertex_array;
    const Glase_Font *fonts = renderer->fonts;
    int font_count = renderer->font_count;
    char error[128] = {0};
    return !glase_init(renderer, error, sizeof(error)) && error[0] &&
           renderer->program == program && renderer->vertex_array == vertex_array &&
           renderer->fonts == fonts && renderer->font_count == font_count;
}

static bool check_image(const Glase_Renderer *renderer, int width, int height)
{
    Clay_RenderCommand commands[] = {
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
          .boundingBox = {0, 0, 65, 100}, .renderData.clip = {true, false} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_IMAGE,
          .boundingBox = {20, 20, 60, 60},
          .renderData.image = {
              .imageData = &demo_image, .cornerRadius = {.topLeft = 10}
          } },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
          .boundingBox = {54, 26, 4, 8},
          .renderData.rectangle.backgroundColor = {255, 255, 0, 255} },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END },
        { .commandType = CLAY_RENDER_COMMAND_TYPE_IMAGE,
          .boundingBox = {80, 20, 20, 20},
          .renderData.image = {
              .imageData = &demo_image, .backgroundColor = {128, 255, 255, 128}
          } }
    };
    int count = (int)(sizeof(commands) / sizeof(commands[0]));
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    Glase_Renderer image_only = *renderer;
    glase_set_fonts(&image_only, NULL, 0);
    glActiveTexture(GL_TEXTURE1);
    glase_draw(&image_only, (Clay_RenderCommandArray){count, count, commands},
               (Clay_Dimensions){100, 100}, width, height);
    GLint active, unit_zero_texture;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &unit_zero_texture);
    return active == GL_TEXTURE1 && unit_zero_texture == 0 &&
           matches_layout_pixel(21, 21, width, height, 0, 0, 0) &&
           matches_layout_pixel(30, 30, width, height, 255, 0, 0) &&
           matches_layout_pixel(60, 30, width, height, 0, 255, 0) &&
           matches_layout_pixel(30, 60, width, height, 0, 0, 255) &&
           matches_layout_pixel(60, 60, width, height, 128, 128, 128) &&
           matches_layout_pixel(70, 60, width, height, 0, 0, 0) &&
           matches_layout_pixel(56, 30, width, height, 255, 255, 0) &&
           matches_layout_pixel(85, 25, width, height, 64, 0, 0);
}

static PFNGLDRAWARRAYSPROC original_draw_arrays;
static PFNGLDRAWARRAYSINSTANCEDPROC original_draw_arrays_instanced;
static int batch_test_draws;

static void GLAD_API_PTR count_draw_arrays(GLenum mode, GLint first, GLsizei count)
{
    ++batch_test_draws;
    original_draw_arrays(mode, first, count);
}

static void GLAD_API_PTR count_draw_arrays_instanced(GLenum mode, GLint first,
                                                     GLsizei count, GLsizei instances)
{
    ++batch_test_draws;
    original_draw_arrays_instanced(mode, first, count, instances);
}

static bool check_batching(GLFWwindow *window, const Glase_Renderer *renderer)
{
    enum { tile_side = 8, tile_count = tile_side * tile_side, commands_per_clip = tile_count + 4 };
    Clay_RenderCommand commands[2 * commands_per_clip];
    const Clay_Color overlap[] = {{255, 0, 0, 128}, {0, 0, 255, 128}};
    int length = 0;
    for (int side = 0; side < 2; ++side) {
        commands[length++] = (Clay_RenderCommand){
            .commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START,
            .boundingBox = {10 + side * 40, 10, 40, 80},
            .renderData.clip = {true, true}
        };
        for (int tile = 0; tile < tile_count; ++tile) {
            commands[length++] = (Clay_RenderCommand){
                .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
                .boundingBox = {10 + tile % tile_side * 10, 10 + tile / tile_side * 10, 8, 8},
                .renderData.rectangle.backgroundColor = {40, 60, 80, 255}
            };
        }
        for (int layer = 0; layer < 2; ++layer) {
            commands[length++] = (Clay_RenderCommand){
                .commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE,
                .boundingBox = {20, 30, 60, 40},
                .renderData.rectangle.backgroundColor = overlap[(layer + side) % 2]
            };
        }
        commands[length++] = (Clay_RenderCommand){.commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END};
    }

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    GLuint host_buffer;
    glGenBuffers(1, &host_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, host_buffer);
    glScissor(1, 2, 3, 4);
    glEnable(GL_SCISSOR_TEST);

    original_draw_arrays = glad_glDrawArrays;
    original_draw_arrays_instanced = glad_glDrawArraysInstanced;
    batch_test_draws = 0;
    glad_glDrawArrays = count_draw_arrays;
    glad_glDrawArraysInstanced = count_draw_arrays_instanced;
    glase_draw(renderer, (Clay_RenderCommandArray){length, length, commands},
               (Clay_Dimensions){100, 100}, width, height);
    glad_glDrawArrays = original_draw_arrays;
    glad_glDrawArraysInstanced = original_draw_arrays_instanced;

    GLint buffer, scissor[4];
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_SCISSOR_BOX, scissor);
    bool restored = (GLuint)buffer == host_buffer && glIsEnabled(GL_SCISSOR_TEST) &&
                    scissor[0] == 1 && scissor[1] == 2 && scissor[2] == 3 && scissor[3] == 4;
    glDisable(GL_SCISSOR_TEST);
    glDeleteBuffers(1, &host_buffer);
    printf("Rectangle batching scene: %d draw calls for %d rectangles.\n",
           batch_test_draws, 2 * (tile_count + 2));
    return restored && glGetError() == GL_NO_ERROR &&
           matches_layout_pixel(39, 49, width, height, 64, 0, 128) &&
           matches_layout_pixel(59, 49, width, height, 128, 0, 64) &&
           matches_layout_pixel(5, 49, width, height, 0, 0, 0) &&
           matches_layout_pixel(95, 49, width, height, 0, 0, 0) &&
           batch_test_draws == 4;
}

static bool check_demo_label(Clay_RenderCommandArray commands, Clay_Dimensions size,
                             int framebuffer_width, int framebuffer_height)
{
    for (int i = 0; i < commands.length; ++i) {
        const Clay_RenderCommand *command = &commands.internalArray[i];
        if (command->commandType != CLAY_RENDER_COMMAND_TYPE_TEXT)
            continue;
        Clay_StringSlice text = command->renderData.text.stringContents;
        if (text.length != 10 || memcmp(text.chars, "GLASE TEXT", 10) != 0)
            continue;

        /* Sample the center of a covered pixel in the first row of G. */
        float scale = command->renderData.text.fontSize / 8.0f;
        int x = (int)((command->boundingBox.x + 2.5f * scale) *
                      framebuffer_width / size.width);
        int y = framebuffer_height - 1 -
                (int)((command->boundingBox.y + 1.5f * scale) *
                      framebuffer_height / size.height);
        return matches_pixel(x, y, 255, 255, 255);
    }
    return false;
}

static bool draw_frame(GLFWwindow *window, Glase_Renderer *renderer,
                       bool check, float layout_scale, float delta_time)
{
    int width, height, framebuffer_width, framebuffer_height;
    glfwGetWindowSize(window, &width, &height);
    glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
    if (width <= 0 || height <= 0 || framebuffer_width <= 0 || framebuffer_height <= 0)
        return !check;

    Clay_Dimensions size = { width * layout_scale, height * layout_scale };
    double pointer_x, pointer_y;
    glfwGetCursorPos(window, &pointer_x, &pointer_y);
    Clay_SetPointerState((Clay_Vector2){ (float)pointer_x * layout_scale,
                                       (float)pointer_y * layout_scale },
                        glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
    Clay_UpdateScrollContainers(false, scroll_delta, delta_time);
    scroll_delta = (Clay_Vector2){0};
    Clay_RenderCommandArray commands = layout_ui(size);

    /* Run temporary pixel fixtures before drawing the frame we will present. */
    glDisable(GL_SCISSOR_TEST);
    if (check && (!check_nested_clips(renderer, framebuffer_width, framebuffer_height) ||
                  !check_shapes(renderer, framebuffer_width, framebuffer_height) ||
                  !check_text(renderer, framebuffer_width, framebuffer_height) ||
                  !check_image(renderer, framebuffer_width, framebuffer_height))) {
        fprintf(stderr, "GLASE pixel fixture failed at %dx%d.\n", width, height);
        return false;
    }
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
        int row_y = framebuffer_height - 1 -
                    (int)(105 * framebuffer_height / size.height);
        int below_panel = (int)(12 * framebuffer_height / size.height);
        if (!matches_pixel(6, 6, 255, 0, 0) ||
            !matches_pixel(18, 6, 0, 0, 255) ||
            !matches_pixel(framebuffer_width * 3 / 4, header_y, 51, 98, 184) ||
            !matches_pixel(framebuffer_width / 5, body_y, 42, 126, 112) ||
            !matches_pixel(framebuffer_width / 2, row_y, 222, 166, 72) ||
            !matches_pixel(framebuffer_width / 2, below_panel, 15, 20, 28) ||
            !check_demo_label(commands, size, framebuffer_width, framebuffer_height) ||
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
    Glase_Glyph demo_glyphs[demo_letter_count];
    Glase_Font demo_font = {0};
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
    glfwSetScrollCallback(window, scroll_window);

    uint32_t capacity = Clay_MinMemorySize();
    clay_memory = malloc(capacity);
    if (!clay_memory) {
        fprintf(stderr, "Could not allocate Clay arena.\n");
        goto cleanup;
    }
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, clay_memory),
                    (Clay_Dimensions){ 960, 540 },
                    (Clay_ErrorHandler){ .errorHandlerFunction = report_clay_error });
    demo_font = demo_create_font(demo_glyphs);
    demo_image = create_demo_image();
    if (!demo_font.texture || !demo_image.texture || glGetError() != GL_NO_ERROR) {
        fprintf(stderr, "Could not create the demo textures.\n");
        goto cleanup;
    }
    glase_set_fonts(&renderer, &demo_font, 1);
    Clay_SetMeasureTextFunction(glase_measure_text, &renderer);

    if (check) {
        if (!check_duplicate_init(&renderer)) {
            fprintf(stderr, "GLASE duplicate initialization check failed.\n");
            goto cleanup;
        }
        glfwPollEvents();
        if (!draw_frame(window, &renderer, true, 1.0f, 0.0f))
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
        if (!draw_frame(window, &renderer, true, 1.0f, 0.0f) ||
            !draw_frame(window, &renderer, true, 0.5f, 0.0f))
            goto cleanup;

        Clay_ElementId panel_id = CLAY_ID("ScrollablePanel");
        Clay_ElementData panel = Clay_GetElementData(panel_id);
        Clay_SetPointerState((Clay_Vector2){panel.boundingBox.x + 5,
                                           panel.boundingBox.y + 5}, false);
        scroll_window(window, 0, -1);
        Clay_UpdateScrollContainers(false, scroll_delta, 1.0f / 60.0f);
        Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(panel_id);
        if (!panel.found || !scroll.found || scroll.scrollPosition->y >= 0.0f) {
            fprintf(stderr, "GLASE demo scroll input check failed.\n");
            goto cleanup;
        }
        glfwGetFramebufferSize(window, &width, &height);
        if (!check_spaced_layout(&renderer, width, height) ||
            !check_wrapping(&renderer, 0, 36) || !check_wrapping(&renderer, 3, 54)) {
            fprintf(stderr, "GLASE text spacing or wrapping check failed.\n");
            goto cleanup;
        }
        if (!check_batching(window, &renderer)) {
            fprintf(stderr, "GLASE rectangle batching check failed.\n");
            goto cleanup;
        }
        glase_destroy(&renderer);
        if (renderer.fonts || renderer.font_count || !glase_init(&renderer, error, sizeof(error))) {
            fprintf(stderr, "GLASE reinitialization check failed.\n");
            goto cleanup;
        }
        puts("GLASE frame, image, text, shape, clipping, and scroll input checks passed.");
    } else {
        double previous_frame = glfwGetTime();
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            double now = glfwGetTime();
            if (!draw_frame(window, &renderer, false, 1.0f,
                            (float)(now - previous_frame)))
                goto cleanup;
            previous_frame = now;
        }
    }
    result = EXIT_SUCCESS;

cleanup:
    free(clay_memory);
    glase_destroy(&renderer);
    if (demo_font.texture)
        glDeleteTextures(1, &demo_font.texture);
    if (demo_image.texture)
        glDeleteTextures(1, &demo_image.texture);
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
