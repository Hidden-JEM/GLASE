/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* A recording stand-in for the OpenGL entry points GLASE calls. GLAD 2 routes
 * every GL call through a global function pointer, so installing these stubs
 * lets the unit tests run GLASE's real code without a GPU or a window.
 *
 * Each stub counts the call. Draw calls snapshot the scissor state and the
 * relevant uniforms so the tests can check what would have been drawn, in
 * which order, and under which clip. Knobs on fake_gl make object creation,
 * shader compilation, or program linking fail.
 *
 * Include after glad/gl.h (with GLAD_GL_IMPLEMENTATION) and glase.h.
 */
#ifndef GLASE_TEST_FAKE_GL_H
#define GLASE_TEST_FAKE_GL_H

#include <string.h>

enum {
    FAKE_LOC_RECTANGLE = 1,
    FAKE_LOC_LAYOUT_SIZE,
    FAKE_LOC_COLOR,
    FAKE_LOC_RADII,
    FAKE_LOC_BORDER_WIDTHS,
    FAKE_LOC_TEXTURE_MODE,
    FAKE_LOC_TEXTURE_UV,
    FAKE_LOC_SAMPLER,
    FAKE_LOC_RECTANGLE_BATCH,
    FAKE_LOC_BATCH_BOXES,
    FAKE_LOC_BATCH_COLORS,
    FAKE_LOC_COUNT
};

enum { FAKE_MAX_DRAWS = 512, FAKE_BATCH_MAX = 256 };

typedef struct Fake_Draw {
    int instanced;          /* 1 for glDrawArraysInstanced */
    int instances;          /* instance count, 1 for glDrawArrays */
    int scissor_enabled;
    int scissor[4];         /* x, y, w, h at draw time */
    int texture_mode;
    int rectangle_batch;
    unsigned int texture;   /* bound GL_TEXTURE_2D */
    float rectangle[4];
    float color[4];
    float radii[4];
    float border_widths[4];
    float texture_uv[4];
    float batch_boxes[FAKE_BATCH_MAX][4];
    float batch_colors[FAKE_BATCH_MAX][4];
} Fake_Draw;

typedef struct Fake_GL {
    /* Knobs. Set before glase_init. */
    int fail_create_shader;     /* glCreateShader returns 0 for the Nth call (1-based) */
    int fail_compile;           /* compile status 0 for the Nth glCompileShader (1-based) */
    int fail_create_program;
    int fail_link;
    int fail_gen_vertex_array;
    const char *info_log;

    /* The source passed to glShaderSource for each shader, in creation order. */
    const char *shader_sources[2];

    /* Counters. */
    long calls;
    int shaders_created, shaders_deleted;
    int programs_created, programs_deleted;
    int vertex_arrays_created, vertex_arrays_deleted;
    int textures_deleted;
    int compile_calls;

    /* Minimal state. */
    int scissor_enabled;
    int scissor[4];
    int viewport[4];
    unsigned int texture;
    int ints[FAKE_LOC_COUNT];
    float vec4s[FAKE_LOC_COUNT][4];
    float batch_boxes[FAKE_BATCH_MAX][4];
    float batch_colors[FAKE_BATCH_MAX][4];
    int scissor_calls;

    Fake_Draw draws[FAKE_MAX_DRAWS];
    int draw_count;
    int overflowed;
} Fake_GL;

static Fake_GL fake_gl;

#define FAKE_CALL() (++fake_gl.calls)

static GLuint GLAD_API_PTR fake_glCreateShader(GLenum type)
{
    (void)type;
    FAKE_CALL();
    if (++fake_gl.shaders_created == fake_gl.fail_create_shader) {
        --fake_gl.shaders_created;
        return 0;
    }
    return (GLuint)(100 + fake_gl.shaders_created);
}
static void GLAD_API_PTR fake_glShaderSource(GLuint s, GLsizei n, const GLchar *const *src,
                                             const GLint *len)
{
    (void)len; FAKE_CALL();
    unsigned int index = s - 101u;   /* glCreateShader returns 100 + count */
    if (n > 0 && index < sizeof(fake_gl.shader_sources) / sizeof(fake_gl.shader_sources[0]))
        fake_gl.shader_sources[index] = src[0];
}
static void GLAD_API_PTR fake_glCompileShader(GLuint s) { (void)s; FAKE_CALL(); ++fake_gl.compile_calls; }
static void GLAD_API_PTR fake_glGetShaderiv(GLuint s, GLenum pname, GLint *value)
{
    (void)s; FAKE_CALL();
    if (pname == GL_COMPILE_STATUS)
        *value = fake_gl.compile_calls == fake_gl.fail_compile ? GL_FALSE : GL_TRUE;
}
static inline void fake_copy_log(GLsizei capacity, GLsizei *length, GLchar *log)
{
    const char *text = fake_gl.info_log ? fake_gl.info_log : "fake log";
    size_t n = strlen(text);
    if (capacity <= 0)
        return;
    if (n > (size_t)capacity - 1)
        n = (size_t)capacity - 1;
    memcpy(log, text, n);
    log[n] = 0;
    if (length)
        *length = (GLsizei)n;
}
static void GLAD_API_PTR fake_glGetShaderInfoLog(GLuint s, GLsizei cap, GLsizei *len, GLchar *log)
{ (void)s; FAKE_CALL(); fake_copy_log(cap, len, log); }
static void GLAD_API_PTR fake_glDeleteShader(GLuint s) { FAKE_CALL(); if (s) ++fake_gl.shaders_deleted; }
static GLuint GLAD_API_PTR fake_glCreateProgram(void)
{
    FAKE_CALL();
    if (fake_gl.fail_create_program)
        return 0;
    ++fake_gl.programs_created;
    return 7;
}
static void GLAD_API_PTR fake_glAttachShader(GLuint p, GLuint s) { (void)p; (void)s; FAKE_CALL(); }
static void GLAD_API_PTR fake_glDetachShader(GLuint p, GLuint s) { (void)p; (void)s; FAKE_CALL(); }
static void GLAD_API_PTR fake_glLinkProgram(GLuint p) { (void)p; FAKE_CALL(); }
static void GLAD_API_PTR fake_glGetProgramiv(GLuint p, GLenum pname, GLint *value)
{
    (void)p; FAKE_CALL();
    if (pname == GL_LINK_STATUS)
        *value = fake_gl.fail_link ? GL_FALSE : GL_TRUE;
}
static void GLAD_API_PTR fake_glGetProgramInfoLog(GLuint p, GLsizei cap, GLsizei *len, GLchar *log)
{ (void)p; FAKE_CALL(); fake_copy_log(cap, len, log); }
static void GLAD_API_PTR fake_glDeleteProgram(GLuint p) { FAKE_CALL(); if (p) ++fake_gl.programs_deleted; }
static void GLAD_API_PTR fake_glGenVertexArrays(GLsizei n, GLuint *arrays)
{
    FAKE_CALL();
    for (GLsizei i = 0; i < n; ++i)
        arrays[i] = fake_gl.fail_gen_vertex_array ? 0 : (GLuint)(30 + ++fake_gl.vertex_arrays_created);
}
static void GLAD_API_PTR fake_glDeleteVertexArrays(GLsizei n, const GLuint *arrays)
{
    FAKE_CALL();
    for (GLsizei i = 0; i < n; ++i)
        if (arrays[i])
            ++fake_gl.vertex_arrays_deleted;
}
static void GLAD_API_PTR fake_glDeleteTextures(GLsizei n, const GLuint *textures)
{
    FAKE_CALL();
    for (GLsizei i = 0; i < n; ++i)
        if (textures[i])
            ++fake_gl.textures_deleted;
}
static GLint GLAD_API_PTR fake_glGetUniformLocation(GLuint p, const GLchar *name)
{
    static const char *const names[FAKE_LOC_COUNT] = {
        "", "rectangle", "layout_size", "color", "radii", "border_widths", "texture_mode",
        "texture_uv", "source_texture", "rectangle_batch", "batch_boxes[0]", "batch_colors[0]"
    };
    (void)p; FAKE_CALL();
    for (int i = 1; i < FAKE_LOC_COUNT; ++i)
        if (strcmp(name, names[i]) == 0)
            return i;
    return -1;
}
static inline int fake_location_ok(GLint location)
{
    return location > 0 && location < FAKE_LOC_COUNT;
}
static void GLAD_API_PTR fake_glUniform1i(GLint location, GLint v)
{
    FAKE_CALL();
    if (fake_location_ok(location))
        fake_gl.ints[location] = v;
}
static void GLAD_API_PTR fake_glUniform2f(GLint location, GLfloat x, GLfloat y)
{
    FAKE_CALL();
    if (fake_location_ok(location)) {
        fake_gl.vec4s[location][0] = x;
        fake_gl.vec4s[location][1] = y;
    }
}
static void GLAD_API_PTR fake_glUniform4f(GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w)
{
    FAKE_CALL();
    if (fake_location_ok(location)) {
        fake_gl.vec4s[location][0] = x;
        fake_gl.vec4s[location][1] = y;
        fake_gl.vec4s[location][2] = z;
        fake_gl.vec4s[location][3] = w;
    }
}
static void GLAD_API_PTR fake_glUniform4fv(GLint location, GLsizei count, const GLfloat *v)
{
    FAKE_CALL();
    float (*target)[4] = location == FAKE_LOC_BATCH_BOXES ? fake_gl.batch_boxes :
                         location == FAKE_LOC_BATCH_COLORS ? fake_gl.batch_colors : NULL;
    if (!target || count < 0 || count > FAKE_BATCH_MAX) {
        fake_gl.overflowed = 1;
        return;
    }
    memcpy(target, v, (size_t)count * 4 * sizeof(float));
}
static inline void fake_record_draw(int instanced, int instances)
{
    if (fake_gl.draw_count == FAKE_MAX_DRAWS) {
        fake_gl.overflowed = 1;
        return;
    }
    Fake_Draw *d = &fake_gl.draws[fake_gl.draw_count++];
    d->instanced = instanced;
    d->instances = instances;
    d->scissor_enabled = fake_gl.scissor_enabled;
    memcpy(d->scissor, fake_gl.scissor, sizeof(d->scissor));
    d->texture_mode = fake_gl.ints[FAKE_LOC_TEXTURE_MODE];
    d->rectangle_batch = fake_gl.ints[FAKE_LOC_RECTANGLE_BATCH];
    d->texture = fake_gl.texture;
    memcpy(d->rectangle, fake_gl.vec4s[FAKE_LOC_RECTANGLE], sizeof(d->rectangle));
    memcpy(d->color, fake_gl.vec4s[FAKE_LOC_COLOR], sizeof(d->color));
    memcpy(d->radii, fake_gl.vec4s[FAKE_LOC_RADII], sizeof(d->radii));
    memcpy(d->border_widths, fake_gl.vec4s[FAKE_LOC_BORDER_WIDTHS], sizeof(d->border_widths));
    memcpy(d->texture_uv, fake_gl.vec4s[FAKE_LOC_TEXTURE_UV], sizeof(d->texture_uv));
    if (instanced && instances > 0 && instances <= FAKE_BATCH_MAX) {
        memcpy(d->batch_boxes, fake_gl.batch_boxes, (size_t)instances * 4 * sizeof(float));
        memcpy(d->batch_colors, fake_gl.batch_colors, (size_t)instances * 4 * sizeof(float));
    }
}
static void GLAD_API_PTR fake_glDrawArrays(GLenum mode, GLint first, GLsizei count)
{ (void)mode; (void)first; (void)count; FAKE_CALL(); fake_record_draw(0, 1); }
static void GLAD_API_PTR fake_glDrawArraysInstanced(GLenum mode, GLint first, GLsizei count,
                                                    GLsizei instances)
{ (void)mode; (void)first; (void)count; FAKE_CALL(); fake_record_draw(1, instances); }
static void GLAD_API_PTR fake_glScissor(GLint x, GLint y, GLsizei w, GLsizei h)
{
    FAKE_CALL();
    ++fake_gl.scissor_calls;
    fake_gl.scissor[0] = x;
    fake_gl.scissor[1] = y;
    fake_gl.scissor[2] = w;
    fake_gl.scissor[3] = h;
}
static void GLAD_API_PTR fake_glEnable(GLenum cap)
{ FAKE_CALL(); if (cap == GL_SCISSOR_TEST) fake_gl.scissor_enabled = 1; }
static void GLAD_API_PTR fake_glDisable(GLenum cap)
{ FAKE_CALL(); if (cap == GL_SCISSOR_TEST) fake_gl.scissor_enabled = 0; }
static GLboolean GLAD_API_PTR fake_glIsEnabled(GLenum cap)
{ FAKE_CALL(); return cap == GL_SCISSOR_TEST ? (GLboolean)fake_gl.scissor_enabled : GL_FALSE; }
static GLboolean GLAD_API_PTR fake_glIsEnabledi(GLenum cap, GLuint i) { (void)cap; (void)i; FAKE_CALL(); return GL_FALSE; }
static void GLAD_API_PTR fake_glEnablei(GLenum cap, GLuint i) { (void)cap; (void)i; FAKE_CALL(); }
static void GLAD_API_PTR fake_glDisablei(GLenum cap, GLuint i) { (void)cap; (void)i; FAKE_CALL(); }
static void GLAD_API_PTR fake_glGetIntegerv(GLenum pname, GLint *data)
{
    FAKE_CALL();
    switch (pname) {
    case GL_VIEWPORT: memcpy(data, fake_gl.viewport, sizeof(fake_gl.viewport)); break;
    case GL_SCISSOR_BOX: memcpy(data, fake_gl.scissor, sizeof(fake_gl.scissor)); break;
    case GL_POLYGON_MODE: data[0] = data[1] = GL_FILL; break;
    case GL_ACTIVE_TEXTURE: data[0] = GL_TEXTURE0; break;
    case GL_TEXTURE_BINDING_2D: data[0] = (GLint)fake_gl.texture; break;
    case GL_BLEND_SRC_RGB: case GL_BLEND_SRC_ALPHA: data[0] = GL_ONE; break;
    case GL_BLEND_DST_RGB: case GL_BLEND_DST_ALPHA: data[0] = GL_ZERO; break;
    case GL_BLEND_EQUATION_RGB: case GL_BLEND_EQUATION_ALPHA: data[0] = GL_FUNC_ADD; break;
    default: data[0] = 0; break;
    }
}
static void GLAD_API_PTR fake_glGetBooleani_v(GLenum pname, GLuint i, GLboolean *data)
{ (void)pname; (void)i; FAKE_CALL(); data[0] = data[1] = data[2] = data[3] = GL_TRUE; }
static void GLAD_API_PTR fake_glBlendEquation(GLenum m) { (void)m; FAKE_CALL(); }
static void GLAD_API_PTR fake_glBlendEquationSeparate(GLenum a, GLenum b) { (void)a; (void)b; FAKE_CALL(); }
static void GLAD_API_PTR fake_glBlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d)
{ (void)a; (void)b; (void)c; (void)d; FAKE_CALL(); }
static void GLAD_API_PTR fake_glColorMaski(GLuint i, GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{ (void)i; (void)r; (void)g; (void)b; (void)a; FAKE_CALL(); }
static void GLAD_API_PTR fake_glPolygonMode(GLenum f, GLenum m) { (void)f; (void)m; FAKE_CALL(); }
static void GLAD_API_PTR fake_glViewport(GLint x, GLint y, GLsizei w, GLsizei h)
{
    FAKE_CALL();
    fake_gl.viewport[0] = x;
    fake_gl.viewport[1] = y;
    fake_gl.viewport[2] = w;
    fake_gl.viewport[3] = h;
}
static void GLAD_API_PTR fake_glUseProgram(GLuint p) { (void)p; FAKE_CALL(); }
static void GLAD_API_PTR fake_glBindVertexArray(GLuint a) { (void)a; FAKE_CALL(); }
static void GLAD_API_PTR fake_glActiveTexture(GLenum t) { (void)t; FAKE_CALL(); }
static void GLAD_API_PTR fake_glBindTexture(GLenum target, GLuint t)
{ (void)target; FAKE_CALL(); fake_gl.texture = t; }
static void GLAD_API_PTR fake_glBindSampler(GLuint u, GLuint s) { (void)u; (void)s; FAKE_CALL(); }

/* Install the stubs, reset counters and state, and report GL 3.3 as loaded. */
static inline void fake_gl_install(void)
{
    memset(&fake_gl, 0, sizeof(fake_gl));
    GLAD_GL_VERSION_3_3 = 1;
#define FAKE_SET(name) glad_##name = fake_##name
    FAKE_SET(glCreateShader); FAKE_SET(glShaderSource); FAKE_SET(glCompileShader);
    FAKE_SET(glGetShaderiv); FAKE_SET(glGetShaderInfoLog); FAKE_SET(glDeleteShader);
    FAKE_SET(glCreateProgram); FAKE_SET(glAttachShader); FAKE_SET(glDetachShader);
    FAKE_SET(glLinkProgram); FAKE_SET(glGetProgramiv); FAKE_SET(glGetProgramInfoLog);
    FAKE_SET(glDeleteProgram); FAKE_SET(glGenVertexArrays); FAKE_SET(glDeleteVertexArrays);
    FAKE_SET(glDeleteTextures); FAKE_SET(glGetUniformLocation); FAKE_SET(glUniform1i);
    FAKE_SET(glUniform2f); FAKE_SET(glUniform4f); FAKE_SET(glUniform4fv);
    FAKE_SET(glDrawArrays); FAKE_SET(glDrawArraysInstanced); FAKE_SET(glScissor);
    FAKE_SET(glEnable); FAKE_SET(glDisable); FAKE_SET(glIsEnabled); FAKE_SET(glIsEnabledi);
    FAKE_SET(glEnablei); FAKE_SET(glDisablei); FAKE_SET(glGetIntegerv);
    FAKE_SET(glGetBooleani_v); FAKE_SET(glBlendEquation); FAKE_SET(glBlendEquationSeparate);
    FAKE_SET(glBlendFuncSeparate); FAKE_SET(glColorMaski); FAKE_SET(glPolygonMode);
    FAKE_SET(glViewport); FAKE_SET(glUseProgram); FAKE_SET(glBindVertexArray);
    FAKE_SET(glActiveTexture); FAKE_SET(glBindTexture); FAKE_SET(glBindSampler);
#undef FAKE_SET
}

/* Clear recorded draws and the call counter but keep GL objects and state. */
static inline void fake_gl_reset_log(void)
{
    fake_gl.calls = 0;
    fake_gl.draw_count = 0;
    fake_gl.scissor_calls = 0;
    fake_gl.overflowed = 0;
}

/* Initialize a renderer against the fake. */
static inline Glase_Renderer fake_renderer(void)
{
    Glase_Renderer renderer;
    memset(&renderer, 0, sizeof(renderer));
    glase_init(&renderer, NULL, 0);
    fake_gl_reset_log();
    return renderer;
}

#endif
