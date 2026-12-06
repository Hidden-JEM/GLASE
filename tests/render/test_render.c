/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Pixel and state tests against a real OpenGL 3.3 core context. Each test
 * clears its own framebuffer object, draws hand-built Clay commands with
 * glase_draw, and reads the result back.
 */
#include "../common/render_prelude.h"

static Glase_Renderer renderer;
static Render_Target target;

static const Clay_Color RED = {255, 0, 0, 255};
static const Clay_Color GREEN = {0, 255, 0, 255};
static const Clay_Color BLUE = {0, 0, 255, 255};

static void draw(Clay_RenderCommand *commands, int count, float lw, float lh)
{
    glase_draw(&renderer, render_commands(commands, count), render_size(lw, lh),
               target.width, target.height);
    CHECK_GL_OK();
}

static void begin(int width, int height)
{
    target = render_target(width, height);
    render_clear(&target, 0, 0, 0, 1);
}

static void end(void)
{
    CHECK_GL_OK();
    render_free(&target);
}

/* ---- Fills and blending ---------------------------------------------------- */

static void fill_covers_exact_pixels(void)
{
    begin(100, 100);
    Clay_RenderCommand c = render_rect(10, 20, 30, 40, RED);
    draw(&c, 1, 100, 100);
    CHECK_PIXEL(&target, 10, 20, 255, 0, 0);
    CHECK_PIXEL(&target, 39, 59, 255, 0, 0);
    CHECK_PIXEL(&target, 9, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 40, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 10, 19, 0, 0, 0);
    CHECK_PIXEL(&target, 10, 60, 0, 0, 0);
    end();
}

static void layout_scales_independently_of_framebuffer(void)
{
    begin(100, 100);
    Clay_RenderCommand c = render_rect(10, 10, 10, 10, GREEN);
    draw(&c, 1, 50, 50);             /* 2x in both axes */
    CHECK_PIXEL(&target, 20, 20, 0, 255, 0);
    CHECK_PIXEL(&target, 39, 39, 0, 255, 0);
    CHECK_PIXEL(&target, 19, 19, 0, 0, 0);
    CHECK_PIXEL(&target, 40, 40, 0, 0, 0);
    render_clear(&target, 0, 0, 0, 1);
    draw(&c, 1, 100, 50);            /* 1x horizontally, 2x vertically */
    CHECK_PIXEL(&target, 10, 20, 0, 255, 0);
    CHECK_PIXEL(&target, 19, 39, 0, 255, 0);
    CHECK_PIXEL(&target, 20, 30, 0, 0, 0);
    CHECK_PIXEL(&target, 15, 40, 0, 0, 0);
    end();
}

static void translucent_fills_blend_in_clay_order(void)
{
    /* Red then blue at alpha 128 over white gives (127, 63, 191); the
     * reverse order gives (191, 63, 127). The blue fill is the 65th
     * rectangle, so it lands in a second batch. */
    begin(100, 100);
    render_clear(&target, 1, 1, 1, 1);
    static Clay_RenderCommand commands[66];
    int n = 0;
    for (int i = 0; i < 63; ++i)
        commands[n++] = render_rect((float)i, 90, 1, 1, (Clay_Color){0, 0, 0, 255});
    commands[n++] = render_rect(10, 10, 40, 40, (Clay_Color){255, 0, 0, 128});
    commands[n++] = render_rect(30, 30, 40, 40, (Clay_Color){0, 0, 255, 128});
    draw(commands, n, 100, 100);
    CHECK_PIXEL(&target, 40, 40, 127, 63, 191);
    CHECK_PIXEL(&target, 15, 15, 255, 127, 127);
    CHECK_PIXEL(&target, 60, 60, 127, 127, 255);
    end();
}

static void rounded_rectangle_between_fills_keeps_order(void)
{
    begin(100, 100);
    Clay_RenderCommand commands[3] = {
        render_rect(0, 0, 50, 50, RED),
        render_rect(10, 10, 50, 50, GREEN),
        render_rect(20, 20, 50, 50, BLUE),
    };
    commands[1].renderData.rectangle.cornerRadius = (Clay_CornerRadius){2, 2, 2, 2};
    draw(commands, 3, 100, 100);
    CHECK_PIXEL(&target, 15, 15, 0, 255, 0);
    CHECK_PIXEL(&target, 30, 30, 0, 0, 255);
    CHECK_PIXEL(&target, 5, 5, 255, 0, 0);
    end();
}

/* ---- Rounded corners and borders -------------------------------------------- */

static void each_corner_radius_rounds_its_own_corner(void)
{
    struct { const char *name; Clay_CornerRadius radii; int x, y; } corners[] = {
        {"topLeft", {12, 0, 0, 0}, 0, 0},
        {"topRight", {0, 12, 0, 0}, 39, 0},
        {"bottomLeft", {0, 0, 12, 0}, 0, 39},
        {"bottomRight", {0, 0, 0, 12}, 39, 39},
    };
    for (int i = 0; i < 4; ++i) {
        begin(40, 40);
        Clay_RenderCommand c = render_rect(0, 0, 40, 40, RED);
        c.renderData.rectangle.cornerRadius = corners[i].radii;
        draw(&c, 1, 40, 40);
        for (int j = 0; j < 4; ++j) {
            unsigned char px[4];
            render_pixel(&target, corners[j].x, corners[j].y, px);
            int expect_cut = i == j;
            CHECK_MSG((px[0] == 0) == expect_cut, "%s radius: corner %s pixel is %d",
                      corners[i].name, corners[j].name, px[0]);
        }
        CHECK_PIXEL(&target, 20, 20, 255, 0, 0);
        end();
    }
}

static void oversized_radii_stay_inside_box(void)
{
    begin(100, 40);
    Clay_RenderCommand c = render_rect(0, 0, 100, 40, RED);
    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){500, 500, 500, 500};
    draw(&c, 1, 100, 40);
    /* Radii scale to 20: a pill. Middle filled, extreme corners cut. */
    CHECK_PIXEL(&target, 50, 1, 255, 0, 0);
    CHECK_PIXEL(&target, 1, 20, 255, 0, 0);
    CHECK_PIXEL(&target, 98, 20, 255, 0, 0);
    CHECK_PIXEL(&target, 2, 2, 0, 0, 0);
    CHECK_PIXEL(&target, 97, 37, 0, 0, 0);
    end();
}

static Clay_RenderCommand border(float x, float y, float w, float h, uint16_t l, uint16_t r,
                                 uint16_t t, uint16_t b, float radius)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_BORDER;
    c.boundingBox = (Clay_BoundingBox){x, y, w, h};
    c.renderData.border.color = GREEN;
    c.renderData.border.width = (Clay_BorderWidth){l, r, t, b, 0};
    c.renderData.border.cornerRadius = (Clay_CornerRadius){radius, radius, radius, radius};
    return c;
}

static void border_widths_per_side(void)
{
    begin(40, 40);
    Clay_RenderCommand c = border(0, 0, 40, 40, 2, 4, 6, 8, 0);
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 1, 20, 0, 255, 0);     /* left 0..1 */
    CHECK_PIXEL(&target, 2, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 36, 20, 0, 255, 0);    /* right 36..39 */
    CHECK_PIXEL(&target, 35, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 20, 5, 0, 255, 0);     /* top 0..5 */
    CHECK_PIXEL(&target, 20, 6, 0, 0, 0);
    CHECK_PIXEL(&target, 20, 32, 0, 255, 0);    /* bottom 32..39 */
    CHECK_PIXEL(&target, 20, 31, 0, 0, 0);
    end();
}

static void rounded_border_follows_inner_curve(void)
{
    begin(40, 40);
    Clay_RenderCommand c = border(0, 0, 40, 40, 4, 4, 4, 4, 10);
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 0, 0, 0, 0, 0);        /* outside the outer curve */
    CHECK_PIXEL(&target, 5, 5, 0, 255, 0);      /* between the curves */
    CHECK_PIXEL(&target, 8, 8, 0, 0, 0);        /* inside the inner curve */
    CHECK_PIXEL(&target, 20, 1, 0, 255, 0);
    CHECK_PIXEL(&target, 20, 20, 0, 0, 0);
    end();
}

static void border_wider_than_radius_has_square_inner_corner(void)
{
    begin(40, 40);
    Clay_RenderCommand c = border(0, 0, 40, 40, 12, 12, 12, 12, 4);
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 12, 12, 0, 0, 0);
    CHECK_PIXEL(&target, 11, 11, 0, 255, 0);
    CHECK_PIXEL(&target, 0, 0, 0, 0, 0);
    end();
}

/* ---- Images ------------------------------------------------------------------ */

static GLuint make_quadrant_texture(void)
{
    /* First uploaded row: red, green. Second: blue, white. */
    const unsigned char pixels[] = {255, 0, 0, 255, 0, 255, 0, 255,
                                    0, 0, 255, 255, 255, 255, 255, 255};
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

static Clay_RenderCommand image(Glase_Image *descriptor, Clay_Color tint)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_IMAGE;
    c.boundingBox = (Clay_BoundingBox){0, 0, 40, 40};
    c.renderData.image.imageData = descriptor;
    c.renderData.image.backgroundColor = tint;
    return c;
}

static void image_orientation_follows_uvs(void)
{
    GLuint texture = make_quadrant_texture();
    begin(40, 40);
    Glase_Image first_row_top = {texture, 0, 0, 1, 1};
    Clay_RenderCommand c = image(&first_row_top, (Clay_Color){0, 0, 0, 0});
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 10, 10, 255, 0, 0);
    CHECK_PIXEL(&target, 30, 10, 0, 255, 0);
    CHECK_PIXEL(&target, 10, 30, 0, 0, 255);
    CHECK_PIXEL(&target, 30, 30, 255, 255, 255);

    /* The API guide's example: v0 = 1, v1 = 0 puts the last uploaded row on top. */
    render_clear(&target, 0, 0, 0, 1);
    Glase_Image flipped = {texture, 0, 1, 1, 0};
    c = image(&flipped, (Clay_Color){0, 0, 0, 0});
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 10, 10, 0, 0, 255);
    CHECK_PIXEL(&target, 30, 30, 0, 255, 0);
    end();
    glDeleteTextures(1, &texture);
}

static void image_tint_multiplies(void)
{
    GLuint texture = make_quadrant_texture();
    begin(40, 40);
    Glase_Image descriptor = {texture, 0, 0, 1, 1};
    Clay_RenderCommand c = image(&descriptor, (Clay_Color){255, 0, 0, 255});
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 10, 10, 255, 0, 0);
    CHECK_PIXEL(&target, 30, 10, 0, 0, 0);
    CHECK_PIXEL(&target, 30, 30, 255, 0, 0);

    render_clear(&target, 0, 0, 0, 1);
    c = image(&descriptor, (Clay_Color){255, 255, 255, 128});
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 30, 30, 128, 128, 128);

    render_clear(&target, 0, 0, 0, 1);
    c = image(&descriptor, (Clay_Color){0, 0, 0, 0});
    c.renderData.image.cornerRadius = (Clay_CornerRadius){10, 10, 10, 10};
    draw(&c, 1, 40, 40);
    CHECK_PIXEL(&target, 0, 0, 0, 0, 0);
    CHECK_PIXEL(&target, 10, 10, 255, 0, 0);
    end();
    glDeleteTextures(1, &texture);
}

/* ---- Text ------------------------------------------------------------------- */

static GLuint make_coverage_texture(unsigned char coverage)
{
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &coverage);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

static const Glase_Glyph block_glyph[] = {{'A', 12, 1, 2, 8, 10, 0, 0, 1, 1}};

static Clay_RenderCommand text(const char *chars, Clay_Color color, uint16_t spacing)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_TEXT;
    c.boundingBox = (Clay_BoundingBox){10, 10, 80, 28};
    c.renderData.text.stringContents.chars = chars;
    c.renderData.text.stringContents.length = (int32_t)strlen(chars);
    c.renderData.text.textColor = color;
    c.renderData.text.fontSize = 20;
    c.renderData.text.letterSpacing = spacing;
    return c;
}

static void text_glyphs_land_at_scaled_offsets(void)
{
    GLuint texture = make_coverage_texture(255);
    Glase_Font font = {texture, 10, 14, block_glyph, 1};
    glase_set_fonts(&renderer, &font, 1);
    begin(100, 50);
    Clay_RenderCommand c = text("AA", GREEN, 4);
    draw(&c, 1, 100, 50);
    /* Scale 2: first glyph x 12..27, y 14..33; second starts at pen 38 -> 40..55. */
    CHECK_PIXEL(&target, 12, 14, 0, 255, 0);
    CHECK_PIXEL(&target, 27, 33, 0, 255, 0);
    CHECK_PIXEL(&target, 11, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 20, 13, 0, 0, 0);
    CHECK_PIXEL(&target, 28, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 39, 20, 0, 0, 0);
    CHECK_PIXEL(&target, 40, 20, 0, 255, 0);
    CHECK_PIXEL(&target, 55, 20, 0, 255, 0);
    CHECK_PIXEL(&target, 56, 20, 0, 0, 0);
    end();
    glase_set_fonts(&renderer, NULL, 0);
    glDeleteTextures(1, &texture);
}

static void text_coverage_and_color_alpha_blend(void)
{
    GLuint half = make_coverage_texture(128);
    Glase_Font font = {half, 10, 14, block_glyph, 1};
    glase_set_fonts(&renderer, &font, 1);
    begin(100, 50);
    Clay_RenderCommand c = text("A", GREEN, 0);
    draw(&c, 1, 100, 50);
    CHECK_PIXEL(&target, 20, 20, 0, 128, 0);
    render_clear(&target, 0, 0, 0, 1);
    c = text("A", (Clay_Color){0, 255, 0, 128}, 0);
    draw(&c, 1, 100, 50);
    CHECK_PIXEL(&target, 20, 20, 0, 64, 0);
    end();
    glase_set_fonts(&renderer, NULL, 0);
    glDeleteTextures(1, &half);
}

static void text_between_fills_keeps_order(void)
{
    GLuint texture = make_coverage_texture(255);
    Glase_Font font = {texture, 10, 14, block_glyph, 1};
    glase_set_fonts(&renderer, &font, 1);
    begin(100, 50);
    Clay_RenderCommand commands[3] = {
        render_rect(0, 0, 100, 50, RED),
        text("A", GREEN, 0),
        render_rect(20, 0, 80, 50, BLUE),
    };
    draw(commands, 3, 100, 50);
    CHECK_PIXEL(&target, 5, 5, 255, 0, 0);
    CHECK_PIXEL(&target, 15, 20, 0, 255, 0);
    CHECK_PIXEL(&target, 25, 20, 0, 0, 255);
    end();
    glase_set_fonts(&renderer, NULL, 0);
    glDeleteTextures(1, &texture);
}

/* ---- Clipping ------------------------------------------------------------- */

static void scissor_clips_fills(void)
{
    begin(100, 100);
    Clay_RenderCommand commands[] = {
        render_scissor(10, 10, 40, 40),
        render_scissor(30, 30, 40, 40),
        render_rect(0, 0, 100, 100, RED),
        render_scissor_end(),
        render_rect(0, 0, 100, 100, (Clay_Color){0, 255, 0, 128}),
        render_scissor_end(),
    };
    draw(commands, TEST_COUNT_RENDER(commands), 100, 100);
    CHECK_PIXEL(&target, 35, 35, 127, 128, 0);   /* inner: red then half green */
    CHECK_PIXEL(&target, 15, 15, 0, 128, 0);     /* outer only */
    CHECK_PIXEL(&target, 55, 55, 0, 0, 0);       /* outside both */
    CHECK_PIXEL(&target, 5, 5, 0, 0, 0);
    end();
}

static void scissor_scales_with_framebuffer(void)
{
    begin(100, 100);
    Clay_RenderCommand commands[] = {
        render_scissor(10, 10, 10, 10),
        render_rect(0, 0, 50, 50, BLUE),
        render_scissor_end(),
    };
    draw(commands, 3, 50, 50);
    CHECK_PIXEL(&target, 20, 20, 0, 0, 255);
    CHECK_PIXEL(&target, 39, 39, 0, 0, 255);
    CHECK_PIXEL(&target, 19, 30, 0, 0, 0);
    CHECK_PIXEL(&target, 40, 30, 0, 0, 0);
    end();
}

/* ---- Host state ------------------------------------------------------------- */

static GLuint host_program(void)
{
    const char *vs = "#version 330 core\nvoid main(){gl_Position=vec4(0);}\n";
    const char *fs = "#version 330 core\nout vec4 c;void main(){c=vec4(1);}\n";
    GLuint v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(v, 1, &vs, NULL);
    glShaderSource(f, 1, &fs, NULL);
    glCompileShader(v);
    glCompileShader(f);
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

typedef struct Host_Objects {
    GLuint program, vertex_array, texture0, texture3, sampler, buffer;
} Host_Objects;

static GLint get_int(GLenum name)
{
    GLint value = -1;
    glGetIntegerv(name, &value);
    return value;
}

static void check_host_state(const Host_Objects *h, bool textured, bool blend_on)
{
    GLint v[4];
    CHECK_INT(get_int(GL_CURRENT_PROGRAM), h->program);
    CHECK_INT(get_int(GL_VERTEX_ARRAY_BINDING), h->vertex_array);
    CHECK_INT(get_int(GL_ARRAY_BUFFER_BINDING), h->buffer);
    CHECK_INT(get_int(GL_DRAW_FRAMEBUFFER_BINDING), target.framebuffer);
    glGetIntegerv(GL_VIEWPORT, v);
    CHECK(v[0] == 1 && v[1] == 2 && v[2] == 3 && v[3] == 4);
    glGetIntegerv(GL_SCISSOR_BOX, v);
    CHECK(v[0] == 5 && v[1] == 6 && v[2] == 7 && v[3] == 8);
    CHECK(glIsEnabled(GL_SCISSOR_TEST));
    CHECK(glIsEnabled(GL_DEPTH_TEST));
    CHECK(glIsEnabled(GL_STENCIL_TEST));
    CHECK(glIsEnabled(GL_CULL_FACE));
    CHECK(glIsEnabled(GL_COLOR_LOGIC_OP));
    CHECK(glIsEnabled(GL_SAMPLE_COVERAGE));
    CHECK(!glIsEnabled(GL_RASTERIZER_DISCARD));
    CHECK((bool)glIsEnabled(GL_BLEND) == blend_on);
    CHECK_INT(get_int(GL_BLEND_SRC_RGB), GL_DST_COLOR);
    CHECK_INT(get_int(GL_BLEND_DST_RGB), GL_ZERO);
    CHECK_INT(get_int(GL_BLEND_SRC_ALPHA), GL_ONE);
    CHECK_INT(get_int(GL_BLEND_DST_ALPHA), GL_ONE);
    CHECK_INT(get_int(GL_BLEND_EQUATION_RGB), GL_MAX);
    CHECK_INT(get_int(GL_BLEND_EQUATION_ALPHA), GL_FUNC_REVERSE_SUBTRACT);
    GLboolean mask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    CHECK(mask[0] && !mask[1] && mask[2] && !mask[3]);
    glGetIntegerv(GL_POLYGON_MODE, v);
    CHECK_INT(v[0], GL_LINE);
    CHECK_INT(get_int(GL_ACTIVE_TEXTURE), GL_TEXTURE3);
    CHECK_INT(get_int(GL_TEXTURE_BINDING_2D), h->texture3);
    glActiveTexture(GL_TEXTURE0);
    CHECK_INT(get_int(GL_TEXTURE_BINDING_2D), h->texture0);
    CHECK_INT(get_int(GL_SAMPLER_BINDING), h->sampler);
    glActiveTexture(GL_TEXTURE3);
    (void)textured;
}

static void set_host_state(const Host_Objects *h, bool blend_on)
{
    glUseProgram(h->program);
    glBindVertexArray(h->vertex_array);
    glBindBuffer(GL_ARRAY_BUFFER, h->buffer);
    glViewport(1, 2, 3, 4);
    glScissor(5, 6, 7, 8);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_NEVER);              /* would hide everything if left on */
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT_AND_BACK);      /* would hide everything if left on */
    glEnable(GL_COLOR_LOGIC_OP);
    glLogicOp(GL_CLEAR);                /* would write zeros if left on */
    glEnable(GL_SAMPLE_COVERAGE);
    if (blend_on)
        glEnable(GL_BLEND);
    else
        glDisable(GL_BLEND);
    glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ONE, GL_ONE);
    glBlendEquationSeparate(GL_MAX, GL_FUNC_REVERSE_SUBTRACT);
    glColorMask(GL_TRUE, GL_FALSE, GL_TRUE, GL_FALSE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, h->texture0);
    glBindSampler(0, h->sampler);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, h->texture3);
}

static void reset_host_state(void)
{
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_COLOR_LOGIC_OP);
    glDisable(GL_SAMPLE_COVERAGE);
    glDisable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ZERO);
    glBlendEquation(GL_FUNC_ADD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindSampler(0, 0);
}

static void host_state_is_restored_and_ignored(void)
{
    /* API.md: GLASE "saves and restores the host's viewport, scissor box and
     * enable state, program, vertex array, color mask, blend settings, and
     * other raster state it changes", plus the active texture unit and the
     * unit-zero texture and sampler for text and images. Hostile host state
     * (depth never, cull everything, logic-op clear, polygon lines) must not
     * affect GLASE's output either. */
    GLuint image_texture = make_quadrant_texture();
    GLuint glyph_texture = make_coverage_texture(255);
    Glase_Font font = {glyph_texture, 10, 14, block_glyph, 1};
    Glase_Image descriptor = {image_texture, 0, 0, 1, 1};
    Host_Objects h;
    h.program = host_program();
    glGenVertexArrays(1, &h.vertex_array);
    glGenBuffers(1, &h.buffer);
    h.texture0 = make_coverage_texture(1);
    h.texture3 = make_coverage_texture(2);
    glGenSamplers(1, &h.sampler);

    for (int textured = 0; textured < 2; ++textured) {
        for (int blend_on = 0; blend_on < 2; ++blend_on) {
            begin(100, 50);
            glase_set_fonts(&renderer, textured ? &font : NULL, textured ? 1 : 0);
            Clay_RenderCommand commands[] = {
                render_rect(0, 0, 8, 8, RED),
                render_rect(0, 40, 8, 8, RED),
                text("A", GREEN, 0),
                image(&descriptor, (Clay_Color){0, 0, 0, 0}),
                render_scissor(60, 0, 40, 50),
                render_rect(50, 0, 50, 8, BLUE),
                render_scissor_end(),
            };
            commands[1].renderData.rectangle.cornerRadius = (Clay_CornerRadius){2, 2, 2, 2};
            commands[3].boundingBox = (Clay_BoundingBox){40, 20, 20, 20};
            int count = textured ? TEST_COUNT_RENDER(commands) : 2;
            set_host_state(&h, blend_on);
            glase_draw(&renderer, render_commands(commands, count), render_size(100, 50),
                       target.width, target.height);
            CHECK_GL_OK();
            check_host_state(&h, textured, blend_on);
            reset_host_state();
            CHECK_PIXEL(&target, 4, 4, 255, 0, 0);
            CHECK_PIXEL(&target, 4, 44, 255, 0, 0);
            if (textured) {
                CHECK_PIXEL(&target, 15, 20, 0, 255, 0);
                CHECK_PIXEL(&target, 45, 25, 255, 0, 0);
                CHECK_PIXEL(&target, 70, 4, 0, 0, 255);
                CHECK_PIXEL(&target, 55, 4, 0, 0, 0);
            }
            end();
        }
    }
    glase_set_fonts(&renderer, NULL, 0);
    glDeleteProgram(h.program);
    glDeleteVertexArrays(1, &h.vertex_array);
    glDeleteBuffers(1, &h.buffer);
    glDeleteTextures(1, &h.texture0);
    glDeleteTextures(1, &h.texture3);
    glDeleteSamplers(1, &h.sampler);
    glDeleteTextures(1, &image_texture);
    glDeleteTextures(1, &glyph_texture);
}

static void init_destroy_cycles_cleanly(void)
{
    for (int i = 0; i < 3; ++i) {
        Glase_Renderer r;
        memset(&r, 0, sizeof(r));
        char error[256] = {0};
        CHECK_MSG(glase_init(&r, error, sizeof(error)), "init %d: %s", i, error);
        GLuint program = r.program;
        glase_destroy(&r);
        CHECK(!glIsProgram(program));
        CHECK_GL_OK();
    }
}

int main(void)
{
    if (!render_open())
        return RENDER_SKIP;
    char error[512] = {0};
    if (!glase_init(&renderer, error, sizeof(error))) {
        fprintf(stderr, "glase_init failed: %s\n", error);
        render_close();
        return 1;
    }
    CHECK_RUN(fill_covers_exact_pixels);
    CHECK_RUN(layout_scales_independently_of_framebuffer);
    CHECK_RUN(translucent_fills_blend_in_clay_order);
    CHECK_RUN(rounded_rectangle_between_fills_keeps_order);
    CHECK_RUN(each_corner_radius_rounds_its_own_corner);
    CHECK_RUN(oversized_radii_stay_inside_box);
    CHECK_RUN(border_widths_per_side);
    CHECK_RUN(rounded_border_follows_inner_curve);
    CHECK_RUN(border_wider_than_radius_has_square_inner_corner);
    CHECK_RUN(image_orientation_follows_uvs);
    CHECK_RUN(image_tint_multiplies);
    CHECK_RUN(text_glyphs_land_at_scaled_offsets);
    CHECK_RUN(text_coverage_and_color_alpha_blend);
    CHECK_RUN(text_between_fills_keeps_order);
    CHECK_RUN(scissor_clips_fills);
    CHECK_RUN(scissor_scales_with_framebuffer);
    CHECK_RUN(host_state_is_restored_and_ignored);
    CHECK_RUN(init_destroy_cycles_cleanly);
    glase_destroy(&renderer);
    render_close();
    return check_finish("render");
}
