/*
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#include <renderer.h>
#include <logger.h>

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>


static const char *vertex_shader_source =
    "#version 330 core\n"
    "\n"
    "layout (location = 0) in vec2 position;\n"
    "\n"
    "uniform mat4 projection;\n"
    "\n"
    "void main()\n"
    "{\n"
    "   gl_Position = projection * vec4(position, 0.0, 1.0);\n"
    "}\n";
static const char *fragment_shader_source =
    "#version 330 core\n"
    "\n"
    "out vec4 fragment_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "   fragment_color = vec4(0.20, 0.80, 0.30, 1.0);\n"
    "}\n";
static const float vertices[] = {
    /*
     *    Visual representation
     * A:(400,200) ----- B:(880,200)
     *       | \        |
     *       |   \      |
     *       |     \    |
     *       |       \  |
     *       |         \
     * D:(400,520) ----- C:(880,520)
     */

    /* Triangle 1 - ACB */
     880.0f,   200.0f,  //  B:  top-right
     880.0f,   520.0f,  //  C:  bottom-right
     400.0f,   200.0f,  //  A:  top-left

    /* Triangle 2 - BAC */
     400.0f,   520.0f,  //  D:  bottom-left
     880.0f,   520.0f,  //  C:  bottom-right
     400.0f,   200.0f   //  A:  top-left
};
static GLFWwindow *window = NULL;

static float projection[16];

static int projection_location = -1;
static unsigned int shader_program = 0;
static unsigned int vao = 0;
static unsigned int vbo = 0;


static unsigned int compile_shader(unsigned int type, const char *source);

static void build_orthographic_projection(float width, float height,
        float projection[16]);

static unsigned int create_shader_program(const char *vertex_source,
        const char *fragment_source);

static void framebuffer_size_callback(GLFWwindow *window_handle, int width,
        int height);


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
    window = glfwCreateWindow(width, height, title, NULL, NULL);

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
    int version = gladLoadGL(glfwGetProcAddress);

    if (version == 0)
    {
        LOG_CRITICAL("Failed to initialize GLAD.");

        renderer_shutdown();
        return false;
    }

    LOG_INFO("Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(version),
            GLAD_VERSION_MINOR(version));

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    int framebuffer_width;
    int framebuffer_height;
    glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
    glViewport(0, 0, framebuffer_width, framebuffer_height);

    LOG_INFO("Framebuffer size: %dx%d", framebuffer_width, framebuffer_height);
    LOG_INFO("OpenGL Version:  %s", glGetString(GL_VERSION));
    LOG_INFO("Renderer: %s", glGetString(GL_RENDERER));

    build_orthographic_projection((float)framebuffer_width,
            (float)framebuffer_height, projection);
    /*
     * Wait for one monitor refresh between buffer swaps.
     * Effectively enables VSync
     */
    glfwSwapInterval(1);

    shader_program = create_shader_program(vertex_shader_source,
            fragment_shader_source);

    if (shader_program == 0)
    {
        LOG_CRITICAL("Failed to create shader program.");

        renderer_shutdown();
        return false;
    }

    LOG_INFO("Shader program created successfully, ID=%u", shader_program);
    LOG_INFO("Renderer initialized successfully.");
    LOG_INFO("Clear color configured: R=0.40 G=0.12 B=0.66 A=1.00");

    projection_location = glGetUniformLocation(shader_program, "projection");

    if (projection_location == -1)
    {
        LOG_WARNING("Projection uniform not found.");
    }

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float),
            (void *)0);

    glEnableVertexAttribArray(0);

    LOG_INFO("Vertex Array Object (VAO) created successfully, VAO=%u", vao);
    LOG_INFO("Vertex Buffer Object (VBO) created successfully, VBO=%u", vbo);

    return true;
}

bool renderer_should_close(void)
{
    return glfwWindowShouldClose(window);
}

void renderer_begin_frame(void)
{
    glClearColor(0.40f, 0.12f, 0.66f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(shader_program);

    glBindVertexArray(vao);

    glDrawArrays(GL_TRIANGLES, 0, 6);
    glUniformMatrix4fv(projection_location, 1, GL_FALSE, projection);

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

    if (vbo != 0)
    {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }

    if (vao != 0)
    {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }

    if (shader_program != 0)
    {
        glDeleteProgram(shader_program);
        shader_program = 0;
    }

    if (window != NULL)
    {
        glfwDestroyWindow(window);
        window = NULL;
    }

    glfwTerminate();

    LOG_INFO("Renderer shutdown complete.");
}

static void framebuffer_size_callback(GLFWwindow *window_handle, int width,
        int height)
{
    (void)window_handle;
    glViewport(0, 0, width, height);

    if (shader_program != 0         &&
        projection_location != -1   &&
        width > 0                   &&
        height > 0)
    {
        build_orthographic_projection((float)width, (float)height, projection);

        glUseProgram(shader_program);
        glUniformMatrix4fv(projection_location, 1, GL_FALSE, projection);
    }
}

static unsigned int compile_shader(unsigned int type, const char* source)
{
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    int success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char info_log[1024];
        glGetShaderInfoLog(shader, sizeof(info_log), NULL, info_log);

        LOG_ERROR("Shader compilation failed: %s", info_log);

        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

static unsigned int create_shader_program(const char* vertex_source,
        const char* fragment_source)
{
    unsigned int vertex_shader = compile_shader(GL_VERTEX_SHADER,
            vertex_source);

    if (vertex_shader == 0)
    {
        return 0;
    }

    unsigned int fragment_shader = compile_shader(GL_FRAGMENT_SHADER,
            fragment_source);

    if (fragment_shader == 0)
    {
        glDeleteShader(vertex_shader);
        return 0;
    }

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);
    int success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success)
    {
        char info_log[1024];
        glGetProgramInfoLog(program, sizeof(info_log), NULL, info_log);

        LOG_ERROR("Shader program linking failed: %s", info_log);

        glDeleteProgram(program);
        program = 0;
    }

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    return program;
}

static void build_orthographic_projection(float width, float height,
        float projection[16])
{
    /*
     * Orthographic projection:
     *
     * [    2/w     0       0       -1  ]
     * [     0    -2/h      0        1  ]
     * [     0      0      -1        0  ]
     * [     0      0       0        1  ]
     */
    projection[0]  =  2.0f / width;
    projection[1]  =  0.0f;
    projection[2]  =  0.0f;
    projection[3]  =  0.0f;

    projection[4]  =  0.0f;
    projection[5]  = -2.0f / height;
    projection[6]  =  0.0f;
    projection[7]  =  0.0f;

    projection[8]  =  0.0f;
    projection[9]  =  0.0f;
    projection[10] = -1.0f;
    projection[11] =  0.0f;

    projection[12] = -1.0f;
    projection[13] =  1.0f;
    projection[14] =  0.0f;
    projection[15] =  1.0f;
}
