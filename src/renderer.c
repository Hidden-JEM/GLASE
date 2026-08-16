/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#include <renderer.h>
#include <logger.h>

#include <GLFW/glfw3.h>

static GLFWwindow *window = NULL;


static void framebuffer_size_callback(
        GLFWwindow *window_handle,
        int width,
        int height)
{
    (void)window_handle;

    glViewport(
            0,
            0,
            width,
            height
            );

    LOG_INFO("Framebuffer resized: %dx%d", width, height);
}

bool renderer_init(int width, int height, const char* title)
{
    LOG_INFO("Initializing renderer.");

    if (!glfwInit())
    {
        LOG_CRITICAL("Failed to initialize GLFW.");
        return false;
    }

    /*
     * Request an OpenGL 3.3 Core context.
     */
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window = glfwCreateWindow(
            width,
            height,
            title,
            NULL,
            NULL
    );

    if (window == NULL)
    {
        LOG_CRITICAL("Failed to create GLFW window.");
        glfwTerminate();
        return false;
    }

    /*
     * OpenGL commands issued by this thread will now operate
     * on this window's OpenGL context
     */
    glfwMakeContextCurrent(window);

    glfwSetFramebufferSizeCallback(
            window,
            framebuffer_size_callback
            );

    int framebuffer_width;
    int framebuffer_height;

    glfwGetFramebufferSize(
            window,
            &framebuffer_width,
            &framebuffer_height
            );

    glViewport(
            0,
            0,
            framebuffer_width,
            framebuffer_height
            );

    LOG_INFO("Framebuffer size: %dx%d", framebuffer_width, framebuffer_height);
    LOG_INFO("OpenGL Version:  %s", glGetString(GL_VERSION));
    LOG_INFO("Renderer: %s", glGetString(GL_RENDERER));
    
    /*
     * Wait for one monitor refresh between buffer swaps.
     * Effectively enables VSync
     */
    glfwSwapInterval(1);

    LOG_INFO("Renderer initialized successfully.");

    LOG_INFO("Clear color configured: R=0.40 G=0.12 B=0.66 A=1.00");

    return true;
}

bool renderer_should_close(void)
{
    return glfwWindowShouldClose(window);
}

void renderer_begin_frame(void)
{
    glClearColor(
            0.40f,
            0.12f,
            0.66f,
            1.0f
            );

    glClear(GL_COLOR_BUFFER_BIT);
}

void renderer_end_frame(void)
{
    glfwSwapBuffers(window);
}

void renderer_poll_events(void)
{
    glfwPollEvents();
}

void renderer_shutdown(void)
{
    LOG_INFO("Shutting down renderer.");

    if (window != NULL)
    {
        glfwDestroyWindow(window);
        window = NULL;
    }

    glfwTerminate();

    LOG_INFO("Renderer shutdown complete.");
}
