/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Shared setup for tests that need a real OpenGL 3.3 core context. A hidden
 * GLFW window supplies the context and every test draws into its own
 * RGBA8 framebuffer object, so results don't depend on the window size or the
 * display's pixel format. Without a display the test exits with 77, which
 * CTest reports as skipped. On a headless Linux machine run under xvfb-run.
 */
#ifndef GLASE_TEST_RENDER_PRELUDE_H
#define GLASE_TEST_RENDER_PRELUDE_H

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#undef GLAD_GL_IMPLEMENTATION

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

#include <stdlib.h>

#include "check.h"

#define RENDER_SKIP 77
#define TEST_COUNT_RENDER(array) ((int)(sizeof(array) / sizeof((array)[0])))

static GLFWwindow *render_window;

static inline int render_open(void)
{
    if (!glfwInit()) {
        fprintf(stderr, "No display for an OpenGL context; skipping.\n");
        return 0;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    render_window = glfwCreateWindow(64, 64, "GLASE tests", NULL, NULL);
    if (!render_window) {
        fprintf(stderr, "Could not create an OpenGL 3.3 core context; skipping.\n");
        glfwTerminate();
        return 0;
    }
    glfwMakeContextCurrent(render_window);
    if (!gladLoadGL(glfwGetProcAddress)) {
        fprintf(stderr, "Could not load OpenGL with GLAD; skipping.\n");
        glfwDestroyWindow(render_window);
        glfwTerminate();
        return 0;
    }
    printf("OpenGL renderer: %s\n", (const char *)glGetString(GL_RENDERER));
    return 1;
}

static inline void render_close(void)
{
    glfwDestroyWindow(render_window);
    glfwTerminate();
}

typedef struct Render_Target {
    GLuint framebuffer, color;
    int width, height;
} Render_Target;

static inline Render_Target render_target(int width, int height)
{
    Render_Target t;
    t.width = width;
    t.height = height;
    glGenTextures(1, &t.color);
    glBindTexture(GL_TEXTURE_2D, t.color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &t.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    return t;
}

static inline void render_clear(const Render_Target *t, float r, float g, float b, float a)
{
    glBindFramebuffer(GL_FRAMEBUFFER, t->framebuffer);
    glViewport(0, 0, t->width, t->height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

static inline void render_free(Render_Target *t)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &t->framebuffer);
    glDeleteTextures(1, &t->color);
}

/* Read the framebuffer pixel at (x, y) measured from the top-left. */
static inline void render_pixel(const Render_Target *t, int x, int y, unsigned char rgba[4])
{
    glBindFramebuffer(GL_READ_FRAMEBUFFER, t->framebuffer);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x, t->height - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

#define CHECK_PIXEL(target, x, y, r, g, b) \
    do { \
        unsigned char px_[4]; \
        render_pixel((target), (x), (y), px_); \
        CHECK_MSG(abs(px_[0] - (r)) <= 2 && abs(px_[1] - (g)) <= 2 && abs(px_[2] - (b)) <= 2, \
                  "pixel (%d,%d) = (%d,%d,%d), expected (%d,%d,%d)", (x), (y), px_[0], \
                  px_[1], px_[2], (r), (g), (b)); \
    } while (0)

#define CHECK_GL_OK() \
    do { \
        GLenum gl_error_ = glGetError(); \
        CHECK_MSG(gl_error_ == GL_NO_ERROR, "glGetError() = 0x%04x", gl_error_); \
    } while (0)

static inline Clay_RenderCommandArray render_commands(Clay_RenderCommand *commands, int length)
{
    Clay_RenderCommandArray array;
    array.capacity = length;
    array.length = length;
    array.internalArray = commands;
    return array;
}

static inline Clay_RenderCommand render_rect(float x, float y, float w, float h, Clay_Color color)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE;
    command.boundingBox.x = x;
    command.boundingBox.y = y;
    command.boundingBox.width = w;
    command.boundingBox.height = h;
    command.renderData.rectangle.backgroundColor = color;
    return command;
}

static inline Clay_RenderCommand render_scissor(float x, float y, float w, float h)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START;
    command.boundingBox.x = x;
    command.boundingBox.y = y;
    command.boundingBox.width = w;
    command.boundingBox.height = h;
    command.renderData.clip.horizontal = true;
    command.renderData.clip.vertical = true;
    return command;
}

static inline Clay_RenderCommand render_scissor_end(void)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END;
    return command;
}

static inline Clay_Dimensions render_size(float w, float h)
{
    Clay_Dimensions size;
    size.width = w;
    size.height = h;
    return size;
}

#endif
