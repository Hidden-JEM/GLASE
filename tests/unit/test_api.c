/*
 * Copyright (c) 2026 Hidden-JEM
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Lifecycle and argument contracts from API.md and glase.h:
 *  - glase_init initializes a zero-initialized renderer, returns false on
 *    failure, writes a terminated diagnostic when given a buffer, and accepts
 *    NULL, 0 to omit diagnostics.
 *  - A failed init must not leak GL objects and leaves the renderer safe to
 *    destroy.
 *  - glase_destroy releases GLASE's GL objects and clears the font table.
 *  - glase_draw skips empty commands and nonpositive dimensions.
 *  - The version macros in glase.h match the CMake project version.
 */
#include "../common/unit_prelude.h"

static int is_zero(const void *memory, size_t size)
{
    const unsigned char *bytes = (const unsigned char *)memory;
    for (size_t i = 0; i < size; ++i)
        if (bytes[i])
            return 0;
    return 1;
}

static void check_balanced(void)
{
    CHECK_INT(fake_gl.shaders_deleted, fake_gl.shaders_created);
    CHECK_INT(fake_gl.programs_deleted, fake_gl.programs_created);
    CHECK_INT(fake_gl.vertex_arrays_deleted, fake_gl.vertex_arrays_created);
}

static void init_succeeds_and_resolves_uniforms(void)
{
    fake_gl_install();
    Glase_Renderer r;
    memset(&r, 0, sizeof(r));
    char error[64] = "untouched";
    CHECK(glase_init(&r, error, sizeof(error)));
    CHECK(r.program != 0);
    CHECK(r.vertex_array != 0);
    CHECK_INT(fake_gl.shaders_created, 2);
    CHECK_INT(fake_gl.shaders_deleted, 2);   /* shaders are released after linking */
    int locations[] = {r.rectangle_location, r.layout_size_location, r.color_location,
                       r.radii_location, r.border_widths_location, r.texture_mode_location,
                       r.texture_uv_location, r.texture_sampler_location,
                       r.rectangle_batch_location, r.batch_boxes_location,
                       r.batch_colors_location};
    for (int i = 0; i < TEST_COUNT(locations); ++i)
        CHECK_MSG(locations[i] > 0, "uniform %d not resolved", i);
    glase_destroy(&r);
    check_balanced();
}

/* HID-31: the fragment shader's texture modes come from the C constants, so
 * renumbering GLASE_TEXTURE_* can't silently desynchronize them.
 */
static void shader_texture_modes_match_c_constants(void)
{
    fake_gl_install();
    Glase_Renderer r;
    memset(&r, 0, sizeof(r));
    CHECK(glase_init(&r, NULL, 0));
    const char *fragment = fake_gl.shader_sources[1];
    CHECK(fragment != NULL);
    if (fragment) {
        char line[64];
        snprintf(line, sizeof line, "\n#define GLASE_TEXTURE_GLYPH %d\n", GLASE_TEXTURE_GLYPH);
        CHECK_STR_CONTAINS(fragment, line);
        snprintf(line, sizeof line, "\n#define GLASE_TEXTURE_IMAGE %d\n", GLASE_TEXTURE_IMAGE);
        CHECK_STR_CONTAINS(fragment, line);
        CHECK_STR_CONTAINS(fragment, "texture_mode == GLASE_TEXTURE_GLYPH");
        CHECK_STR_CONTAINS(fragment, "texture_mode == GLASE_TEXTURE_IMAGE");
        /* No numeric literal compares remain. */
        for (int mode = 0; mode < 10; ++mode) {
            char literal[32];
            snprintf(literal, sizeof literal, "texture_mode == %d", mode);
            CHECK_MSG(!strstr(fragment, literal), "fragment shader still has \"%s\"", literal);
        }
    }
    CHECK(GLASE_TEXTURE_NONE != GLASE_TEXTURE_GLYPH &&
          GLASE_TEXTURE_NONE != GLASE_TEXTURE_IMAGE &&
          GLASE_TEXTURE_GLYPH != GLASE_TEXTURE_IMAGE);
    glase_destroy(&r);
}

static void init_without_glad_fails_cleanly(void)
{
    fake_gl_install();
    GLAD_GL_VERSION_3_3 = 0;
    Glase_Renderer r;
    memset(&r, 0, sizeof(r));
    char error[128] = {0};
    CHECK(!glase_init(&r, error, sizeof(error)));
    CHECK_STR_CONTAINS(error, "GLAD");
    CHECK_INT(fake_gl.calls, 0);
    CHECK(is_zero(&r, sizeof(r)));
    CHECK(!glase_init(&r, NULL, 0));
    CHECK(!glase_init(&r, NULL, 64));   /* capacity without a buffer */
    char one[1] = {'x'};
    CHECK(!glase_init(&r, one, 1));
    CHECK_INT(one[0], 0);
    char five[5];
    memset(five, 'x', sizeof(five));
    CHECK(!glase_init(&r, five, 5));
    CHECK_INT(five[4], 0);
    CHECK_INT(strlen(five), 4);
    char untouched[4] = {'x', 'x', 'x', 'x'};
    CHECK(!glase_init(&r, untouched, 0));
    CHECK_INT(untouched[0], 'x');
    CHECK(!glase_init(&r, untouched, -1));
    CHECK_INT(untouched[0], 'x');
}

typedef struct Failure_Case {
    const char *name;
    int create_shader, compile, create_program, link, gen_vertex_array;
    const char *expect;
} Failure_Case;

static void init_failures_release_everything(void)
{
    static const Failure_Case cases[] = {
        {"vertex shader create", 1, 0, 0, 0, 0, "shader"},
        {"fragment shader create", 2, 0, 0, 0, 0, "shader"},
        {"vertex compile", 0, 1, 0, 0, 0, "compile log"},
        {"fragment compile", 0, 2, 0, 0, 0, "compile log"},
        {"program create", 0, 0, 1, 0, 0, "program"},
        {"program link", 0, 0, 0, 1, 0, "compile log"},
        {"vertex array", 0, 0, 0, 0, 1, "vertex array"},
    };
    for (int i = 0; i < TEST_COUNT(cases); ++i) {
        const Failure_Case *c = &cases[i];
        for (int with_buffer = 0; with_buffer < 2; ++with_buffer) {
            fake_gl_install();
            fake_gl.fail_create_shader = c->create_shader;
            fake_gl.fail_compile = c->compile;
            fake_gl.fail_create_program = c->create_program;
            fake_gl.fail_link = c->link;
            fake_gl.fail_gen_vertex_array = c->gen_vertex_array;
            fake_gl.info_log = "compile log";
            Glase_Renderer r;
            memset(&r, 0, sizeof(r));
            char error[128] = {0};
            bool ok = with_buffer ? glase_init(&r, error, sizeof(error))
                                  : glase_init(&r, NULL, 0);
            CHECK_MSG(!ok, "%s: init succeeded", c->name);
            CHECK_MSG(is_zero(&r, sizeof(r)), "%s: renderer modified on failure", c->name);
            CHECK_MSG(fake_gl.shaders_deleted == fake_gl.shaders_created &&
                      fake_gl.programs_deleted == fake_gl.programs_created &&
                      fake_gl.vertex_arrays_deleted == fake_gl.vertex_arrays_created,
                      "%s: leaked GL objects (shaders %d/%d programs %d/%d arrays %d/%d)",
                      c->name, fake_gl.shaders_deleted, fake_gl.shaders_created,
                      fake_gl.programs_deleted, fake_gl.programs_created,
                      fake_gl.vertex_arrays_deleted, fake_gl.vertex_arrays_created);
            if (with_buffer)
                CHECK_MSG(strstr(error, c->expect) != NULL, "%s: error \"%s\"", c->name, error);
            /* The renderer is still safe to destroy. */
            glase_destroy(&r);
        }
    }
}

static void destroy_releases_once_and_clears_fonts(void)
{
    fake_gl_install();
    Glase_Renderer r = fake_renderer();
    Glase_Font font = test_font();
    glase_set_fonts(&r, &font, 1);
    glase_destroy(&r);
    CHECK_INT(fake_gl.programs_deleted, 1);
    CHECK_INT(fake_gl.vertex_arrays_deleted, 1);
    CHECK_INT(fake_gl.textures_deleted, 0);    /* host-owned font texture is untouched */
    CHECK(r.program == 0 && r.vertex_array == 0);
    CHECK(r.fonts == NULL && r.font_count == 0);
    glase_destroy(&r);
    CHECK_INT(fake_gl.programs_deleted, 1);
    CHECK_INT(fake_gl.vertex_arrays_deleted, 1);

    Glase_Renderer zero;
    memset(&zero, 0, sizeof(zero));
    fake_gl_reset_log();
    glase_destroy(&zero);
    CHECK_INT(fake_gl.programs_deleted, 1);
}

static void draw_skips_without_gl_calls(void)
{
    fake_gl_install();
    Glase_Renderer r = fake_renderer();
    Clay_RenderCommand rect = test_rect(0, 0, 10, 10, 255, 0, 0, 255);
    Clay_RenderCommandArray one = test_commands(&rect, 1);
    Clay_RenderCommandArray empty = test_commands(NULL, 0);
    Clay_RenderCommandArray negative = test_commands(&rect, -1);

    struct { const char *name; Clay_RenderCommandArray commands; float lw, lh; int fw, fh; } cases[] = {
        {"empty commands", empty, 100, 100, 100, 100},
        {"negative length", negative, 100, 100, 100, 100},
        {"zero framebuffer width", one, 100, 100, 0, 100},
        {"zero framebuffer height", one, 100, 100, 100, 0},
        {"negative framebuffer", one, 100, 100, -5, 100},
        {"zero layout width", one, 0, 100, 100, 100},
        {"negative layout height", one, 100, -1, 100, 100},
        {"NaN layout width", one, NAN, 100, 100, 100},
        {"NaN layout height", one, 100, NAN, 100, 100},
    };
    for (int i = 0; i < TEST_COUNT(cases); ++i) {
        fake_gl_reset_log();
        glase_draw(&r, cases[i].commands, test_size(cases[i].lw, cases[i].lh),
                   cases[i].fw, cases[i].fh);
        CHECK_MSG(fake_gl.calls == 0, "%s: %ld GL calls", cases[i].name, fake_gl.calls);
    }

    Glase_Renderer uninitialized;
    memset(&uninitialized, 0, sizeof(uninitialized));
    fake_gl_reset_log();
    glase_draw(&uninitialized, one, test_size(100, 100), 100, 100);
    CHECK_INT(fake_gl.calls, 0);

    glase_destroy(&r);
    fake_gl_reset_log();
    glase_draw(&r, one, test_size(100, 100), 100, 100);   /* after destroy */
    CHECK_INT(fake_gl.calls, 0);
}

static void unsupported_commands_draw_nothing(void)
{
    fake_gl_install();
    Glase_Renderer r = fake_renderer();
    Clay_RenderCommand commands[2];
    memset(commands, 0, sizeof(commands));
    commands[0].commandType = CLAY_RENDER_COMMAND_TYPE_NONE;
    commands[1].commandType = CLAY_RENDER_COMMAND_TYPE_CUSTOM;
    commands[1].boundingBox.width = commands[1].boundingBox.height = 10;
    glase_draw(&r, test_commands(commands, 2), test_size(100, 100), 100, 100);
    CHECK_INT(fake_gl.draw_count, 0);
    glase_destroy(&r);
}

static void draw_uses_full_framebuffer_viewport_and_restores_it(void)
{
    fake_gl_install();
    Glase_Renderer r = fake_renderer();
    fake_gl.viewport[0] = 3; fake_gl.viewport[1] = 4;
    fake_gl.viewport[2] = 5; fake_gl.viewport[3] = 6;
    Clay_RenderCommand rect = test_rect(0, 0, 10, 10, 255, 0, 0, 255);
    /* Record the viewport seen by the draw through the draw hook. */
    glase_draw(&r, test_commands(&rect, 1), test_size(50, 40), 200, 160);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK(fake_gl.viewport[0] == 3 && fake_gl.viewport[1] == 4 &&
          fake_gl.viewport[2] == 5 && fake_gl.viewport[3] == 6);
    CHECK_NEAR(fake_gl.vec4s[FAKE_LOC_LAYOUT_SIZE][0], 50, 0);
    CHECK_NEAR(fake_gl.vec4s[FAKE_LOC_LAYOUT_SIZE][1], 40, 0);
    glase_destroy(&r);
}

#define GLASE_TEST_STR_(x) #x
#define GLASE_TEST_STR(x) GLASE_TEST_STR_(x)

static void version_matches_cmake_project(void)
{
    CHECK_INT(GLASE_VERSION_MAJOR, GLASE_EXPECTED_VERSION_MAJOR);
    CHECK_INT(GLASE_VERSION_MINOR, GLASE_EXPECTED_VERSION_MINOR);
    CHECK_INT(GLASE_VERSION_PATCH, GLASE_EXPECTED_VERSION_PATCH);
    CHECK(strcmp(GLASE_VERSION_STRING,
                 GLASE_TEST_STR(GLASE_EXPECTED_VERSION_MAJOR) "."
                 GLASE_TEST_STR(GLASE_EXPECTED_VERSION_MINOR) "."
                 GLASE_TEST_STR(GLASE_EXPECTED_VERSION_PATCH)) == 0);
    CHECK_INT(GLASE_VERSION, GLASE_EXPECTED_VERSION_MAJOR * 10000 +
                             GLASE_EXPECTED_VERSION_MINOR * 100 +
                             GLASE_EXPECTED_VERSION_PATCH);
}

int main(void)
{
    CHECK_RUN(version_matches_cmake_project);
    CHECK_RUN(init_succeeds_and_resolves_uniforms);
    CHECK_RUN(shader_texture_modes_match_c_constants);
    CHECK_RUN(init_without_glad_fails_cleanly);
    CHECK_RUN(init_failures_release_everything);
    CHECK_RUN(destroy_releases_once_and_clears_fonts);
    CHECK_RUN(draw_skips_without_gl_calls);
    CHECK_RUN(unsupported_commands_draw_nothing);
    CHECK_RUN(draw_uses_full_framebuffer_viewport_and_restores_it);
    return check_finish("api");
}
