/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
/* Private GLASE implementation header: shaders, renderer setup and teardown,
 * and glase_error.
 *
 * Included first by glase.h when GLASE_IMPLEMENTATION is defined. Uses the
 * public declarations in glase.h, GLAD, and snprintf (<stdio.h>). Defines
 * GLASE_TEXTURE_* and GLASE_RECTANGLE_BATCH_SIZE for draw.h and text.h;
 * glase.h undefines GLASE_RECTANGLE_BATCH_SIZE after the last header.
 */
#ifndef GLASE_IMPLEMENTATION_INCLUDED
#error "glase/detail/renderer.h is private. Include glase.h with GLASE_IMPLEMENTATION defined."
#endif
#define GLASE_DETAIL_RENDERER_H

/* Values of the texture_mode uniform. These are macros, not an enum, so the
 * shader source below is generated from the same definitions.
 */
#define GLASE_TEXTURE_NONE 0
#define GLASE_TEXTURE_GLYPH 1
#define GLASE_TEXTURE_IMAGE 2

#define GLASE_RECTANGLE_BATCH_SIZE 64
#define GLASE_STRINGIFY_VALUE(value) #value
#define GLASE_STRINGIFY(value) GLASE_STRINGIFY_VALUE(value)
#define GLASE_GLSL_DEFINE(name) "#define " #name " " GLASE_STRINGIFY(name) "\n"

static const char *glase_vertex_source =
    "#version 330 core\n"
    "uniform vec4 rectangle;\n"
    "uniform vec2 layout_size;\n"
    "uniform bool rectangle_batch;\n"
    "uniform vec4 batch_boxes[" GLASE_STRINGIFY(GLASE_RECTANGLE_BATCH_SIZE) "];\n"
    "uniform vec4 batch_colors[" GLASE_STRINGIFY(GLASE_RECTANGLE_BATCH_SIZE) "];\n"
    "out vec2 local_position;\n"
    "flat out vec4 batch_color;\n"
    "const vec2 corners[4] = vec2[4](vec2(0,0), vec2(1,0),"
    "                              vec2(0,1), vec2(1,1));\n"
    "void main() {\n"
    "    vec4 box = rectangle;\n"
    "    if (rectangle_batch) {\n"
    "        box = batch_boxes[gl_InstanceID];\n"
    "        batch_color = batch_colors[gl_InstanceID];\n"
    "    }\n"
    "    local_position = corners[gl_VertexID] * box.zw;\n"
    "    vec2 position = box.xy + local_position;\n"
    "    vec2 clip = position / layout_size * vec2(2,-2) + vec2(-1,1);\n"
    "    gl_Position = vec4(clip, 0, 1);\n"
    "}\n";

static const char *glase_fragment_source =
    "#version 330 core\n"
    GLASE_GLSL_DEFINE(GLASE_TEXTURE_GLYPH)
    GLASE_GLSL_DEFINE(GLASE_TEXTURE_IMAGE)
    "in vec2 local_position;\n"
    "flat in vec4 batch_color;\n"
    "uniform vec4 rectangle;\n"
    "uniform vec4 color;\n"
    "uniform vec4 radii;\n"
    "uniform vec4 border_widths;\n"
    "uniform int texture_mode;\n"
    "uniform vec4 texture_uv;\n"
    "uniform sampler2D source_texture;\n"
    "uniform bool rectangle_batch;\n"
    "out vec4 fragment_color;\n"
    /* Each corner is a quarter ellipse, measured inward from its box corner. */
    "bool inside_corner(vec2 point, vec2 radius) {\n"
    "    if (any(lessThanEqual(radius, vec2(0))) ||"
    "        any(greaterThanEqual(point, radius))) return true;\n"
    "    vec2 delta = point / radius - vec2(1);\n"
    "    return dot(delta, delta) <= 1.0;\n"
    "}\n"
    "bool inside_shape(vec2 point, vec2 size, vec4 rx, vec4 ry) {\n"
    "    return inside_corner(point, vec2(rx.x, ry.x)) &&\n"
    "           inside_corner(vec2(size.x - point.x, point.y), vec2(rx.y, ry.y)) &&\n"
    "           inside_corner(vec2(point.x, size.y - point.y), vec2(rx.z, ry.z)) &&\n"
    "           inside_corner(size - point, vec2(rx.w, ry.w));\n"
    "}\n"
    "void main() {\n"
    "    if (rectangle_batch) {\n"
    "        fragment_color = batch_color;\n"
    "        return;\n"
    "    }\n"
    "    vec2 size = rectangle.zw;\n"
    "    if (texture_mode == GLASE_TEXTURE_GLYPH) {\n"
    "        vec2 uv = mix(texture_uv.xy, texture_uv.zw, local_position / size);\n"
    "        fragment_color = vec4(color.rgb, color.a * texture(source_texture, uv).r);\n"
    "        return;\n"
    "    }\n"
    "    if (!inside_shape(local_position, size, radii, radii)) discard;\n"
    "    if (any(greaterThan(border_widths, vec4(0)))) {\n"
    /* Move each inside edge inward by its own border width. */
    "        vec2 inner_min = border_widths.xz;\n"
    "        vec2 inner_size = size - inner_min - border_widths.yw;\n"
    "        vec2 point = local_position - inner_min;\n"
    "        vec4 rx = radii - border_widths.xyxy;\n"
    "        vec4 ry = radii - border_widths.zzww;\n"
    "        if (all(greaterThanEqual(point, vec2(0))) &&\n"
    "            all(lessThan(point, inner_size)) &&\n"
    "            inside_shape(point, inner_size, rx, ry)) discard;\n"
    "    }\n"
    "    fragment_color = color;\n"
    "    if (texture_mode == GLASE_TEXTURE_IMAGE) {\n"
    "        vec2 uv = mix(texture_uv.xy, texture_uv.zw, local_position / size);\n"
    "        fragment_color *= texture(source_texture, uv);\n"
    "    }\n"
    "}\n";

#undef GLASE_GLSL_DEFINE
#undef GLASE_STRINGIFY
#undef GLASE_STRINGIFY_VALUE

static bool glase_error(char *error, int capacity, const char *message)
{
    if (error && capacity > 0)
        snprintf(error, (size_t)capacity, "%s", message);
    return false;
}

static GLuint glase_compile(GLenum type, const char *source,
                            char *error, int capacity)
{
    GLuint shader = glCreateShader(type);
    if (!shader) {
        glase_error(error, capacity, "Could not create GLASE shader.");
        return 0;
    }

    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint compiled;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;

    glase_error(error, capacity, "Could not compile GLASE shader.");
    if (error && capacity > 1)
        glGetShaderInfoLog(shader, capacity, NULL, error);
    glDeleteShader(shader);
    return 0;
}

bool glase_init(Glase_Renderer *renderer, char *error, int error_capacity)
{
    if (renderer->program)
        return glase_error(error, error_capacity, "GLASE renderer is already initialized.");

    if (!GLAD_GL_VERSION_3_3)
        return glase_error(error, error_capacity, "Load OpenGL 3.3 with GLAD first.");

    GLuint vertex = glase_compile(GL_VERTEX_SHADER, glase_vertex_source,
                                  error, error_capacity);
    if (!vertex)
        return false;

    GLuint fragment = glase_compile(GL_FRAGMENT_SHADER, glase_fragment_source,
                                    error, error_capacity);
    if (!fragment) {
        glDeleteShader(vertex);
        return false;
    }

    GLuint program = glCreateProgram();
    if (program) {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDetachShader(program, vertex);
        glDetachShader(program, fragment);
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!program)
        return glase_error(error, error_capacity, "Could not create GLASE program.");

    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        glase_error(error, error_capacity, "Could not link GLASE program.");
        if (error && error_capacity > 1)
            glGetProgramInfoLog(program, error_capacity, NULL, error);
        glDeleteProgram(program);
        return false;
    }

    GLuint vertex_array = 0;
    glGenVertexArrays(1, &vertex_array);
    if (!vertex_array) {
        glDeleteProgram(program);
        return glase_error(error, error_capacity, "Could not create GLASE vertex array.");
    }

    renderer->program = program;
    renderer->vertex_array = vertex_array;
    renderer->rectangle_location = glGetUniformLocation(program, "rectangle");
    renderer->layout_size_location = glGetUniformLocation(program, "layout_size");
    renderer->color_location = glGetUniformLocation(program, "color");
    renderer->radii_location = glGetUniformLocation(program, "radii");
    renderer->border_widths_location = glGetUniformLocation(program, "border_widths");
    renderer->texture_mode_location = glGetUniformLocation(program, "texture_mode");
    renderer->texture_uv_location = glGetUniformLocation(program, "texture_uv");
    renderer->texture_sampler_location = glGetUniformLocation(program, "source_texture");
    renderer->rectangle_batch_location = glGetUniformLocation(program, "rectangle_batch");
    renderer->batch_boxes_location = glGetUniformLocation(program, "batch_boxes[0]");
    renderer->batch_colors_location = glGetUniformLocation(program, "batch_colors[0]");
    return true;
}

#ifdef GLASE_ENABLE_SYSTEM_FONTS
static void glase_release_system_font(Glase_Renderer *renderer);
#endif

void glase_destroy(Glase_Renderer *renderer)
{
#ifdef GLASE_ENABLE_SYSTEM_FONTS
    glase_release_system_font(renderer);
#endif
    if (renderer->vertex_array)
        glDeleteVertexArrays(1, &renderer->vertex_array);
    if (renderer->program)
        glDeleteProgram(renderer->program);
    renderer->vertex_array = 0;
    renderer->program = 0;
    glase_set_fonts(renderer, NULL, 0);
}
