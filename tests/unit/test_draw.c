/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Command dispatch in glase_draw, checked against the fake GL:
 *  - square-corner fills batch in groups of up to 64 and keep Clay's order,
 *    flushing before a scissor change or a different command (README)
 *  - nested scissor commands intersect, map layout units to framebuffer
 *    pixels, and restore the parent clip on SCISSOR_END (API.md)
 *  - text, image, and border commands reach the shader with the documented
 *    geometry, UVs, tint, and widths
 */
#include "../common/unit_prelude.h"

static Glase_Renderer renderer;

static void setup(void)
{
    fake_gl_install();
    renderer = fake_renderer();
}

static void teardown(void)
{
    glase_destroy(&renderer);
}

static void draw(Clay_RenderCommand *commands, int count, float lw, float lh, int fw, int fh)
{
    fake_gl_reset_log();
    glase_draw(&renderer, test_commands(commands, count), test_size(lw, lh), fw, fh);
    CHECK(!fake_gl.overflowed);
}

#define CHECK_SCISSOR(d, x, y, w, h) \
    CHECK_MSG((d).scissor[0] == (x) && (d).scissor[1] == (y) && \
              (d).scissor[2] == (w) && (d).scissor[3] == (h), \
              "scissor (%d,%d,%d,%d), expected (%d,%d,%d,%d)", (d).scissor[0], \
              (d).scissor[1], (d).scissor[2], (d).scissor[3], (x), (y), (w), (h))

#define CHECK_VEC4(v, a, b, c, d, tol) \
    CHECK_MSG(fabs((v)[0] - (a)) <= (tol) && fabs((v)[1] - (b)) <= (tol) && \
              fabs((v)[2] - (c)) <= (tol) && fabs((v)[3] - (d)) <= (tol), \
              "%s = (%g,%g,%g,%g), expected (%g,%g,%g,%g)", #v, (double)(v)[0], \
              (double)(v)[1], (double)(v)[2], (double)(v)[3], (double)(a), (double)(b), \
              (double)(c), (double)(d))

/* ---- Rectangle batching -------------------------------------------------- */

static void batches_split_at_64(void)
{
    setup();
    static const int sizes[] = {1, 63, 64, 65, 128, 130};
    static Clay_RenderCommand commands[130];
    for (int s = 0; s < TEST_COUNT(sizes); ++s) {
        int n = sizes[s];
        for (int i = 0; i < n; ++i)
            commands[i] = test_rect((float)i, 0, 1, 1, 10, 20, 30, 255);
        draw(commands, n, 200, 200, 200, 200);
        int expected_draws = (n + 63) / 64;
        CHECK_MSG(fake_gl.draw_count == expected_draws, "%d rects: %d draws, expected %d",
                  n, fake_gl.draw_count, expected_draws);
        int seen = 0;
        for (int d = 0; d < fake_gl.draw_count; ++d) {
            const Fake_Draw *draw_call = &fake_gl.draws[d];
            CHECK(draw_call->instanced && draw_call->rectangle_batch);
            CHECK(draw_call->instances >= 1 && draw_call->instances <= 64);
            for (int i = 0; i < draw_call->instances; ++i, ++seen)
                CHECK_MSG(draw_call->batch_boxes[i][0] == (float)seen,
                          "%d rects: instance %d of draw %d is rect %g", n, i, d,
                          (double)draw_call->batch_boxes[i][0]);
        }
        CHECK_INT(seen, n);
    }
    teardown();
}

static void batch_carries_geometry_and_normalized_color(void)
{
    setup();
    Clay_RenderCommand commands[2] = {
        test_rect(1.5f, 2.5f, 3, 4, 255, 0, 51, 255),
        test_rect(10, 20, 30, 40, 0, 255, 0, 127.5f),
    };
    draw(commands, 2, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 1);
    const Fake_Draw *d = &fake_gl.draws[0];
    CHECK_VEC4(d->batch_boxes[0], 1.5, 2.5, 3, 4, 0);
    CHECK_VEC4(d->batch_colors[0], 1, 0, 0.2, 1, 1e-6);
    CHECK_VEC4(d->batch_boxes[1], 10, 20, 30, 40, 0);
    CHECK_VEC4(d->batch_colors[1], 0, 1, 0, 0.5, 1e-6);
    teardown();
}

static void invisible_rectangles_are_skipped(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_rect(0, 0, 0, 10, 255, 255, 255, 255),
        test_rect(0, 0, 10, 0, 255, 255, 255, 255),
        test_rect(0, 0, -5, 10, 255, 255, 255, 255),
        test_rect(0, 0, 10, 10, 255, 255, 255, 0),
        test_rect(0, 0, NAN, 10, 255, 255, 255, 255),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 0);
    /* The same with rounded corners goes through the shape path. */
    for (int i = 0; i < TEST_COUNT(commands); ++i)
        commands[i].renderData.rectangle.cornerRadius.topLeft = 2;
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 0);
    teardown();
}

static void rounded_rectangle_flushes_and_keeps_order(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_rect(0, 0, 10, 10, 255, 0, 0, 128),
        test_rect(1, 0, 10, 10, 0, 255, 0, 128),
        test_rect(2, 0, 10, 10, 0, 0, 255, 128),
        test_rect(3, 0, 10, 10, 255, 255, 0, 128),
    };
    commands[2].renderData.rectangle.cornerRadius.bottomRight = 3;
    draw(commands, 4, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 3);
    if (fake_gl.draw_count == 3) {
        CHECK(fake_gl.draws[0].instanced && fake_gl.draws[0].instances == 2);
        CHECK(!fake_gl.draws[1].instanced && !fake_gl.draws[1].rectangle_batch);
        CHECK_VEC4(fake_gl.draws[1].rectangle, 2, 0, 10, 10, 0);
        CHECK_INT(fake_gl.draws[1].texture_mode, GLASE_TEXTURE_NONE);
        CHECK(fake_gl.draws[2].instanced && fake_gl.draws[2].instances == 1);
        CHECK_NEAR(fake_gl.draws[2].batch_boxes[0][0], 3, 0);
    }
    teardown();
}

static void scissor_flushes_pending_batch(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_rect(0, 0, 10, 10, 255, 0, 0, 255),
        test_scissor(0, 0, 50, 50, true, true),
        test_rect(0, 0, 10, 10, 0, 255, 0, 255),
        test_scissor_end(),
        test_rect(0, 0, 10, 10, 0, 0, 255, 255),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 3);
    if (fake_gl.draw_count == 3) {
        CHECK(!fake_gl.draws[0].scissor_enabled);
        CHECK(fake_gl.draws[1].scissor_enabled);
        CHECK_SCISSOR(fake_gl.draws[1], 0, 50, 50, 50);
        CHECK(!fake_gl.draws[2].scissor_enabled);
        CHECK_NEAR(fake_gl.draws[2].batch_colors[0][2], 1, 0);
    }
    teardown();
}

static void demo_scene_uses_four_draws(void)
{
    /* The README's 132-rectangle, two-clip scene: "the batched renderer
     * issued 4" draws. */
    setup();
    static Clay_RenderCommand commands[2 * (64 + 4)];
    int length = 0;
    for (int side = 0; side < 2; ++side) {
        commands[length++] = test_scissor(10 + side * 40.0f, 10, 40, 80, true, true);
        for (int tile = 0; tile < 64; ++tile)
            commands[length++] = test_rect(10 + tile % 8 * 10.0f, 10 + tile / 8 * 10.0f, 8, 8,
                                           40, 60, 80, 255);
        commands[length++] = test_rect(20, 30, 60, 40, 255, 0, 0, 128);
        commands[length++] = test_rect(20, 30, 60, 40, 0, 0, 255, 128);
        commands[length++] = test_scissor_end();
    }
    draw(commands, length, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 4);
    teardown();
}

/* ---- Clipping ------------------------------------------------------------- */

static void scissor_maps_layout_to_framebuffer(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor(10, 20, 30, 40, true, true),
        test_rect(0, 0, 100, 100, 255, 255, 255, 255),
        test_scissor_end(),
    };
    /* 2x scale: left 20, top 40, right 80, bottom 120; GL origin is bottom-left. */
    draw(commands, 3, 100, 100, 200, 200);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK(fake_gl.draws[0].scissor_enabled);
    CHECK_SCISSOR(fake_gl.draws[0], 20, 80, 60, 80);
    /* Independent axis scales: 100x50 layout on a 300x200 framebuffer. */
    draw(commands, 3, 100, 50, 300, 200);
    /* y 20..60 exceeds the 50-unit layout, so bottom clamps to 200 px. */
    CHECK_SCISSOR(fake_gl.draws[0], 30, 0, 90, 120);
    teardown();
}

static void scissor_rounds_and_clamps_edges(void)
{
    setup();
    CHECK_INT(glase_clip_edge(1, 3, 10), 3);       /* 3.33 -> 3 */
    CHECK_INT(glase_clip_edge(1.5, 3, 10), 5);     /* 5.0 -> 5 */
    CHECK_INT(glase_clip_edge(2, 3, 10), 7);       /* 6.67 -> 7 */
    CHECK_INT(glase_clip_edge(-4, 3, 10), 0);
    CHECK_INT(glase_clip_edge(NAN, 3, 10), 0);
    CHECK_INT(glase_clip_edge(99, 3, 10), 10);
    CHECK_INT(glase_clip_edge(1e30, 3, 10), 10);
    CHECK_INT(glase_clip_edge(INFINITY, 3, 10), 10);

    Clay_RenderCommand commands[] = {
        test_scissor(-50, -50, 500, 500, true, true),
        test_rect(0, 0, 10, 10, 255, 255, 255, 255),
        test_scissor_end(),
    };
    draw(commands, 3, 100, 100, 100, 100);
    CHECK_SCISSOR(fake_gl.draws[0], 0, 0, 100, 100);
    teardown();
}

static void nested_scissors_intersect_and_restore(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor(10, 10, 50, 50, true, true),       /* 10..60 */
        test_scissor(40, 40, 50, 50, true, true),       /* 40..90 -> 40..60 */
        test_rect(0, 0, 100, 100, 255, 0, 0, 255),
        test_scissor_end(),
        test_rect(0, 0, 100, 100, 0, 255, 0, 255),
        test_scissor_end(),
        test_rect(0, 0, 100, 100, 0, 0, 255, 255),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 3);
    if (fake_gl.draw_count == 3) {
        CHECK_SCISSOR(fake_gl.draws[0], 40, 40, 20, 20);
        CHECK(fake_gl.draws[1].scissor_enabled);
        CHECK_SCISSOR(fake_gl.draws[1], 10, 40, 50, 50);
        CHECK(!fake_gl.draws[2].scissor_enabled);
    }
    teardown();
}

static void disjoint_scissors_clip_everything(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor(0, 0, 20, 20, true, true),
        test_scissor(50, 50, 20, 20, true, true),
        test_rect(0, 0, 100, 100, 255, 0, 0, 255),
        test_scissor_end(),
        test_scissor_end(),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK(fake_gl.draws[0].scissor_enabled);
    CHECK_MSG(fake_gl.draws[0].scissor[2] >= 0 && fake_gl.draws[0].scissor[3] >= 0 &&
              (fake_gl.draws[0].scissor[2] == 0 || fake_gl.draws[0].scissor[3] == 0),
              "scissor %dx%d should be empty and nonnegative", fake_gl.draws[0].scissor[2],
              fake_gl.draws[0].scissor[3]);
    teardown();
}

static void single_axis_scissors(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor(10, 10, 80, 80, true, true),   /* parent 10..90 both axes */
        test_scissor(20, 30, 20, 20, true, false),  /* horizontal only: x 20..40 */
        test_rect(0, 0, 100, 100, 255, 0, 0, 255),
        test_scissor_end(),
        test_scissor(20, 30, 20, 20, false, true),  /* vertical only: y 30..50 */
        test_rect(0, 0, 100, 100, 255, 0, 0, 255),
        test_scissor_end(),
        test_scissor(20, 30, 20, 20, false, false), /* floating root: both axes */
        test_rect(0, 0, 100, 100, 255, 0, 0, 255),
        test_scissor_end(),
        test_scissor_end(),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 3);
    if (fake_gl.draw_count == 3) {
        CHECK_SCISSOR(fake_gl.draws[0], 20, 10, 20, 80);
        CHECK_SCISSOR(fake_gl.draws[1], 10, 50, 80, 20);
        CHECK_SCISSOR(fake_gl.draws[2], 20, 50, 20, 20);
    }
    teardown();
}

static void unbalanced_scissor_commands(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor_end(),                              /* stray end is ignored */
        test_rect(0, 0, 10, 10, 255, 0, 0, 255),
        test_scissor(0, 0, 50, 50, true, true),
        test_scissor_end(),
        test_scissor_end(),                              /* one too many */
        test_rect(0, 0, 10, 10, 0, 255, 0, 255),
        test_scissor(0, 0, 30, 30, true, true),          /* never closed */
        test_rect(0, 0, 10, 10, 0, 0, 255, 255),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 3);
    if (fake_gl.draw_count == 3) {
        CHECK(!fake_gl.draws[0].scissor_enabled);
        CHECK(!fake_gl.draws[1].scissor_enabled);
        CHECK(fake_gl.draws[2].scissor_enabled);
        CHECK_SCISSOR(fake_gl.draws[2], 0, 70, 30, 30);
    }
    /* The host had scissor test off, so it is off again afterward. */
    CHECK(!fake_gl.scissor_enabled);
    teardown();
}

static void deep_nesting_uses_heap_stack(void)
{
    /* glase_draw keeps 16 clips on the stack and allocates for deeper trees.
     * Each level shrinks by one unit on every side. */
    setup();
    enum { depth = 40 };
    static Clay_RenderCommand commands[2 * depth + 1];
    int n = 0;
    for (int i = 0; i < depth; ++i)
        commands[n++] = test_scissor((float)i, (float)i, 200.0f - 2 * i, 200.0f - 2 * i, true, true);
    commands[n++] = test_rect(0, 0, 200, 200, 255, 0, 0, 255);
    for (int i = 0; i < depth; ++i)
        commands[n++] = test_scissor_end();
    draw(commands, n, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK_SCISSOR(fake_gl.draws[0], depth - 1, depth - 1, 200 - 2 * (depth - 1),
                  200 - 2 * (depth - 1));
    CHECK(!fake_gl.scissor_enabled);

    /* Exactly at the boundary between stack and heap storage. */
    for (int d = 14; d <= 18; ++d) {
        n = 0;
        for (int i = 0; i < d; ++i)
            commands[n++] = test_scissor((float)i, 0, 200, 200, true, true);
        commands[n++] = test_rect(0, 0, 200, 200, 255, 0, 0, 255);
        for (int i = 0; i < d; ++i)
            commands[n++] = test_scissor_end();
        draw(commands, n, 200, 200, 200, 200);
        CHECK_MSG(fake_gl.draw_count == 1 && fake_gl.draws[0].scissor[0] == d - 1,
                  "depth %d: scissor x %d", d, fake_gl.draws[0].scissor[0]);
    }
    teardown();
}

/* ---- Rounded shapes and borders ----------------------------------------- */

static void corner_radii_clamped_and_scaled(void)
{
    setup();
    Clay_RenderCommand c = test_rect(0, 0, 100, 40, 255, 255, 255, 255);
    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){30, 10, 30, 10};
    draw(&c, 1, 100, 100, 100, 100);
    /* Left side needs 60 in a 40-unit height: every corner scales by 2/3. */
    CHECK_VEC4(fake_gl.draws[0].radii, 20, 20.0 / 3, 20, 20.0 / 3, 1e-4);

    /* Only the right side overflows: tr + br = 60 in a 40-unit height. */
    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){0, 30, 0, 30};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_VEC4(fake_gl.draws[0].radii, 0, 20, 0, 20, 1e-4);

    /* Only the bottom overflows a short, wide box. */
    c = test_rect(0, 0, 40, 100, 255, 255, 255, 255);
    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){0, 0, 30, 30};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_VEC4(fake_gl.draws[0].radii, 0, 0, 20, 20, 1e-4);

    c = test_rect(0, 0, 100, 40, 255, 255, 255, 255);
    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){5, -3, 0, 2};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_VEC4(fake_gl.draws[0].radii, 5, 0, 0, 2, 0);

    c.renderData.rectangle.cornerRadius = (Clay_CornerRadius){1000, 1000, 1000, 1000};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_VEC4(fake_gl.draws[0].radii, 20, 20, 20, 20, 1e-3);
    teardown();
}

static Clay_RenderCommand border_command(uint16_t l, uint16_t r, uint16_t t, uint16_t b)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_BORDER;
    c.boundingBox = (Clay_BoundingBox){5, 6, 50, 40};
    c.renderData.border.color = (Clay_Color){0, 0, 255, 255};
    c.renderData.border.width = (Clay_BorderWidth){l, r, t, b, 0};
    return c;
}

static void borders_pass_per_side_widths(void)
{
    setup();
    Clay_RenderCommand c = border_command(1, 2, 3, 4);
    c.renderData.border.cornerRadius = (Clay_CornerRadius){6, 6, 6, 6};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK_VEC4(fake_gl.draws[0].border_widths, 1, 2, 3, 4, 0);
    CHECK_VEC4(fake_gl.draws[0].rectangle, 5, 6, 50, 40, 0);
    CHECK_VEC4(fake_gl.draws[0].radii, 6, 6, 6, 6, 0);
    CHECK_INT(fake_gl.draws[0].texture_mode, GLASE_TEXTURE_NONE);

    c = border_command(0, 0, 0, 0);
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 0);

    /* A border after a fill draws with border widths; the next fill shape
     * must not inherit them. */
    Clay_RenderCommand seq[2] = {border_command(2, 2, 2, 2),
                                 test_rect(0, 0, 10, 10, 255, 0, 0, 255)};
    seq[1].renderData.rectangle.cornerRadius.topLeft = 1;
    draw(seq, 2, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 2);
    CHECK_VEC4(fake_gl.draws[1].border_widths, 0, 0, 0, 0, 0);
    teardown();
}

/* ---- Text ------------------------------------------------------------------ */

static Glase_Font fonts[1];

static Clay_RenderCommand text_command(const char *text, uint16_t size, uint16_t spacing)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_TEXT;
    c.boundingBox = (Clay_BoundingBox){10, 20, 100, 30};
    c.renderData.text.stringContents = test_cstr(text);
    c.renderData.text.textColor = (Clay_Color){255, 128, 0, 255};
    c.renderData.text.fontSize = size;
    c.renderData.text.letterSpacing = spacing;
    return c;
}

static void text_glyphs_placed_from_pen_and_line_top(void)
{
    setup();
    fonts[0] = test_font();
    glase_set_fonts(&renderer, fonts, 1);
    Clay_RenderCommand c = text_command("AB", 20, 3);
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 2);
    if (fake_gl.draw_count == 2) {
        const Fake_Draw *a = &fake_gl.draws[0], *b = &fake_gl.draws[1];
        /* 'A': offset (0.5, 2), size 3x4, scaled by 2. */
        CHECK_VEC4(a->rectangle, 11, 24, 6, 8, 1e-5);
        CHECK_VEC4(a->texture_uv, 0, 0, 0.25, 0.5, 0);
        /* 'B': pen = 10 + 1*2 + 3 spacing; offset (0, 1), size 2x3. */
        CHECK_VEC4(b->rectangle, 15, 22, 4, 6, 1e-5);
        CHECK_INT(a->texture_mode, GLASE_TEXTURE_GLYPH);
        CHECK_INT(a->texture, 42);
        CHECK_VEC4(a->color, 1, 128 / 255.0, 0, 1, 1e-6);
    }
    teardown();
}

static void text_spaces_advance_without_drawing(void)
{
    setup();
    fonts[0] = test_font();
    glase_set_fonts(&renderer, fonts, 1);
    Clay_RenderCommand c = text_command("A A", 10, 0);
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 2);
    if (fake_gl.draw_count == 2)
        CHECK_NEAR(fake_gl.draws[1].rectangle[0], 10 + 1 + 64 + 0.5, 1e-5);
    teardown();
}

static void text_draw_advance_matches_measurement(void)
{
    /* "GLASE measures and renders UTF-8 code points using the same advances
     * and letter spacing." With glyphs whose drawable box equals their
     * advance, the last glyph's right edge must land at box.x + measured
     * width. Letter spacing is left at 0 here; how spacing reaches Clay's
     * box is covered by test_measure's clay_text_box_matches_drawn_width. */
    static const Glase_Glyph block_glyphs[] = {
        {'A', 3, 0, 0, 3, 5, 0, 0, 1, 1},
        {'B', 5, 0, 0, 5, 5, 0, 0, 1, 1},
        {0xe9, 7, 0, 0, 7, 5, 0, 0, 1, 1},
        {0xfffd, 4, 0, 0, 4, 5, 0, 0, 1, 1},
    };
    setup();
    fonts[0] = (Glase_Font){9, 10, 12, block_glyphs, TEST_COUNT(block_glyphs)};
    glase_set_fonts(&renderer, fonts, 1);
    const char *texts[] = {"A", "AB", "A\xc3\xa9Z", "\377BA\xc3\xa9"};
    for (int i = 0; i < TEST_COUNT(texts); ++i) {
        Clay_RenderCommand c = text_command(texts[i], 20, 0);
        draw(&c, 1, 400, 400, 400, 400);
        Clay_TextElementConfig config = test_text_config(0, 20, 0);
        float width = glase_measure_text(test_cstr(texts[i]), &config, &renderer).width;
        CHECK_MSG(fake_gl.draw_count > 0, "%s drew nothing", texts[i]);
        if (!fake_gl.draw_count)
            continue;
        const Fake_Draw *last = &fake_gl.draws[fake_gl.draw_count - 1];
        float right = last->rectangle[0] + last->rectangle[2];
        CHECK_MSG(fabs(right - (10 + width)) < 1e-4, "%s: glyphs end at %g, measured end %g",
                  texts[i], (double)right, (double)(10 + width));
    }
    teardown();
}

static void text_skipped_when_not_drawable(void)
{
    setup();
    fonts[0] = test_font();
    Clay_RenderCommand c = text_command("AB", 20, 0);
    draw(&c, 1, 200, 200, 200, 200);              /* no fonts registered */
    CHECK_INT(fake_gl.draw_count, 0);
    glase_set_fonts(&renderer, fonts, 1);
    c.renderData.text.textColor.a = 0;
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 0);
    c = text_command("AB", 0, 0);
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 0);
    c = text_command("AB", 20, 0);
    c.renderData.text.fontId = 1;
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 0);
    fonts[0].texture = 0;
    c = text_command("AB", 20, 0);
    draw(&c, 1, 200, 200, 200, 200);
    CHECK_INT(fake_gl.draw_count, 0);
    teardown();
}

/* ---- Images ---------------------------------------------------------------- */

static Clay_RenderCommand image_command(void *data, Clay_Color tint)
{
    Clay_RenderCommand c;
    memset(&c, 0, sizeof(c));
    c.commandType = CLAY_RENDER_COMMAND_TYPE_IMAGE;
    c.boundingBox = (Clay_BoundingBox){4, 8, 48, 24};
    c.renderData.image.imageData = data;
    c.renderData.image.backgroundColor = tint;
    return c;
}

static void image_uses_descriptor_uvs_and_tint(void)
{
    setup();
    Glase_Image image = {77, 0.0f, 1.0f, 1.0f, 0.0f};
    Clay_RenderCommand c = image_command(&image, (Clay_Color){0, 0, 0, 0});
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 1);
    CHECK_INT(fake_gl.draws[0].texture, 77);
    CHECK_INT(fake_gl.draws[0].texture_mode, GLASE_TEXTURE_IMAGE);
    CHECK_VEC4(fake_gl.draws[0].texture_uv, 0, 1, 1, 0, 0);
    CHECK_VEC4(fake_gl.draws[0].color, 1, 1, 1, 1, 0);     /* all-zero tint = untinted */
    CHECK_VEC4(fake_gl.draws[0].rectangle, 4, 8, 48, 24, 0);

    c = image_command(&image, (Clay_Color){255, 0, 0, 128});
    c.renderData.image.cornerRadius = (Clay_CornerRadius){4, 4, 4, 4};
    draw(&c, 1, 100, 100, 100, 100);
    CHECK_VEC4(fake_gl.draws[0].color, 1, 0, 0, 128 / 255.0, 1e-6);
    CHECK_VEC4(fake_gl.draws[0].radii, 4, 4, 4, 4, 0);
    CHECK_VEC4(fake_gl.draws[0].border_widths, 0, 0, 0, 0, 0);
    teardown();
}

static void image_skipped_without_texture(void)
{
    setup();
    Glase_Image empty = {0, 0, 0, 1, 1};
    Clay_RenderCommand commands[] = {
        image_command(NULL, (Clay_Color){0, 0, 0, 0}),
        image_command(&empty, (Clay_Color){0, 0, 0, 0}),
    };
    draw(commands, 2, 100, 100, 100, 100);
    CHECK_INT(fake_gl.draw_count, 0);
    teardown();
}

/* ---- Command scanning and dispatch (HID-34) ------------------------------- */

static void scan_reports_clip_depth_and_texture_use(void)
{
    setup();
    Clay_RenderCommand commands[] = {
        test_scissor_end(),                         /* stray end doesn't go negative */
        test_scissor(0, 0, 10, 10, true, true),
        test_scissor(0, 0, 10, 10, true, true),
        test_scissor_end(),
        test_scissor(0, 0, 10, 10, true, true),
        test_scissor(0, 0, 10, 10, true, true),
        test_rect(0, 0, 1, 1, 1, 1, 1, 255),
    };
    Glase_Command_Scan scan = glase_scan_commands(&renderer,
                                                  test_commands(commands, TEST_COUNT(commands)));
    CHECK_INT(scan.max_clip_depth, 3);
    CHECK(!scan.uses_textures);

    Clay_RenderCommand text = text_command("A", 10, 0);
    scan = glase_scan_commands(&renderer, test_commands(&text, 1));
    CHECK(!scan.uses_textures);                     /* no fonts registered */
    Glase_Font font = test_font();
    glase_set_fonts(&renderer, &font, 1);
    scan = glase_scan_commands(&renderer, test_commands(&text, 1));
    CHECK(scan.uses_textures);

    Clay_RenderCommand image;
    memset(&image, 0, sizeof image);
    image.commandType = CLAY_RENDER_COMMAND_TYPE_IMAGE;
    glase_set_fonts(&renderer, NULL, 0);
    scan = glase_scan_commands(&renderer, test_commands(&image, 1));
    CHECK(scan.uses_textures);
    teardown();
}

static void intersect_clip_handles_axes_and_floating_roots(void)
{
    Glase_Clip parent = {10, 20, 90, 80};
    Clay_BoundingBox box = {0, 0, 50, 50};
    Clay_Dimensions layout = test_size(100, 100);
    Clay_ClipRenderData both = {true, true}, horizontal = {true, false},
                        vertical = {false, true}, floating = {false, false};

    Glase_Clip c = glase_intersect_clip(parent, box, both, layout, 100, 100);
    CHECK(c.left == 10 && c.top == 20 && c.right == 50 && c.bottom == 50);
    c = glase_intersect_clip(parent, box, horizontal, layout, 100, 100);
    CHECK(c.left == 10 && c.top == 20 && c.right == 50 && c.bottom == 80);
    c = glase_intersect_clip(parent, box, vertical, layout, 100, 100);
    CHECK(c.left == 10 && c.top == 20 && c.right == 90 && c.bottom == 50);
    /* Clay's floating-root scissors omit both flags and clip both axes. */
    c = glase_intersect_clip(parent, box, floating, layout, 100, 100);
    CHECK(c.left == 10 && c.top == 20 && c.right == 50 && c.bottom == 50);
    /* Disjoint boxes collapse to an empty clip, never a negative size. */
    Clay_BoundingBox outside = {95, 85, 5, 5};
    c = glase_intersect_clip(parent, outside, both, layout, 100, 100);
    CHECK(c.right == c.left && c.bottom == c.top);
    /* Layout units scale to framebuffer pixels. */
    c = glase_intersect_clip((Glase_Clip){0, 0, 200, 300}, box, both, layout, 200, 300);
    CHECK(c.left == 0 && c.top == 0 && c.right == 100 && c.bottom == 150);
}

static void unknown_commands_draw_nothing_and_keep_order(void)
{
    setup();
    Clay_RenderCommand none, custom, unknown;
    memset(&none, 0, sizeof none);
    none.commandType = CLAY_RENDER_COMMAND_TYPE_NONE;
    custom = none;
    custom.commandType = CLAY_RENDER_COMMAND_TYPE_CUSTOM;
    custom.boundingBox.width = custom.boundingBox.height = 10;
    unknown = custom;
    unknown.commandType = (Clay_RenderCommandType)99;
    Clay_RenderCommand commands[] = {
        test_rect(0, 0, 10, 10, 255, 0, 0, 128),
        none,
        test_scissor(0, 0, 50, 50, true, true),
        test_rect(1, 0, 10, 10, 0, 255, 0, 128),
        custom,
        test_rect(2, 0, 10, 10, 0, 0, 255, 128),
        unknown,
        test_scissor_end(),
        test_rect(3, 0, 10, 10, 255, 255, 0, 128),
    };
    draw(commands, TEST_COUNT(commands), 100, 100, 100, 100);
    /* Every fill is drawn once, in Clay's order, with its own scissor. */
    int seen = 0;
    for (int d = 0; d < fake_gl.draw_count; ++d) {
        const Fake_Draw *x = &fake_gl.draws[d];
        CHECK(x->instanced);
        for (int i = 0; i < x->instances; ++i, ++seen) {
            CHECK_NEAR(x->batch_boxes[i][0], seen, 0);
            CHECK_INT(x->scissor_enabled, seen == 1 || seen == 2);
            if (seen == 1 || seen == 2)
                CHECK_SCISSOR(*x, 0, 50, 50, 50);
        }
    }
    CHECK_INT(seen, 4);
    CHECK(!fake_gl.scissor_enabled);
    teardown();
}

int main(void)
{
    CHECK_RUN(batches_split_at_64);
    CHECK_RUN(batch_carries_geometry_and_normalized_color);
    CHECK_RUN(invisible_rectangles_are_skipped);
    CHECK_RUN(rounded_rectangle_flushes_and_keeps_order);
    CHECK_RUN(scissor_flushes_pending_batch);
    CHECK_RUN(demo_scene_uses_four_draws);
    CHECK_RUN(scissor_maps_layout_to_framebuffer);
    CHECK_RUN(scissor_rounds_and_clamps_edges);
    CHECK_RUN(nested_scissors_intersect_and_restore);
    CHECK_RUN(disjoint_scissors_clip_everything);
    CHECK_RUN(single_axis_scissors);
    CHECK_RUN(unbalanced_scissor_commands);
    CHECK_RUN(deep_nesting_uses_heap_stack);
    CHECK_RUN(corner_radii_clamped_and_scaled);
    CHECK_RUN(borders_pass_per_side_widths);
    CHECK_RUN(text_glyphs_placed_from_pen_and_line_top);
    CHECK_RUN(text_spaces_advance_without_drawing);
    CHECK_RUN(text_draw_advance_matches_measurement);
    CHECK_RUN(text_skipped_when_not_drawable);
    CHECK_RUN(image_uses_descriptor_uvs_and_tint);
    CHECK_RUN(image_skipped_without_texture);
    CHECK_RUN(scan_reports_clip_depth_and_texture_use);
    CHECK_RUN(intersect_clip_handles_axes_and_floating_roots);
    CHECK_RUN(unknown_commands_draw_nothing_and_keep_order);
    return check_finish("draw");
}
