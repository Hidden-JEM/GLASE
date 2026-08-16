/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#include <renderer.h>

#include <GLFW/glfw3.h>
#include <stdio.h>

static GLFWwindow *window = NULL;

bool renderer_init(int width, int height, const char* title)
{
    if (!glfwInit())
    {
        fprintf(stderr, "ERROR: Failed to initialize GLFW.\n");
        return false;
    }

    window = glfwCreateWindow(
            width,
            height,
            title,
            NULL,
            NULL
    );

    if (window == NULL)
    {
        fprintf(stderr, "ERROR: Failed to create GLFW window.\n");
        glfwTerminate();
        return false;
    }

    return true;
}

bool renderer_should_close(void)
{
    return glfwWindowShouldClose(window);
}

void renderer_poll_events(void)
{
    glfwPollEvents();
}

void renderer_shutdown(void)
{
    if (window != NULL)
    {
        glfwDestroyWindow(window);
        window = NULL;
    }

    glfwTerminate();
}
