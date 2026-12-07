/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Text measurement (glase_measure_text, glase_set_fonts). Promises from
 * API.md: returns dimensions in layout units, scales metrics by
 * fontSize / nominal_size, applies letter spacing, falls back to U+FFFD
 * when present, and issues no OpenGL calls.
 */
#include <stdlib.h>

#include "../common/unit_prelude.h"

static Glase_Renderer renderer;
static Glase_Font fonts[2];

static Clay_Dimensions measure(const char *text, uint16_t font_id, uint16_t size,
                               uint16_t spacing)
{
    Clay_TextElementConfig config = test_text_config(font_id, size, spacing);
    return glase_measure_text(test_cstr(text), &config, &renderer);
}

static void setup(void)
{
    fake_gl_install();
    memset(&renderer, 0, sizeof(renderer));
    fonts[0] = test_font();
    fonts[1] = test_font();
    fonts[1].glyphs = test_glyphs_no_replacement;
    fonts[1].glyph_count = TEST_COUNT(test_glyphs_no_replacement);
    glase_set_fonts(&renderer, fonts, 2);
}

static void width_is_sum_of_advances_at_nominal_size(void)
{
    setup();
    Clay_Dimensions d = measure("AB", 0, 10, 0);
    CHECK_NEAR(d.width, 3, 1e-6);
    CHECK_NEAR(d.height, 12, 1e-6);
    CHECK_NEAR(measure("A", 0, 10, 0).width, 1, 1e-6);
    CHECK_NEAR(measure(" ", 0, 10, 0).width, 64, 1e-6);   /* zero-size glyph still advances */
}

static void scales_by_font_size_over_nominal(void)
{
    setup();
    Clay_Dimensions d = measure("AB", 0, 20, 0);
    CHECK_NEAR(d.width, 6, 1e-5);
    CHECK_NEAR(d.height, 24, 1e-5);
    d = measure("AB", 0, 5, 0);
    CHECK_NEAR(d.width, 1.5, 1e-5);
    CHECK_NEAR(d.height, 6, 1e-5);
    d = measure("A", 0, 65535, 0);    /* largest Clay font size stays finite */
    CHECK(isfinite(d.width) && isfinite(d.height));
    CHECK_NEAR(d.width, 6553.5, 1e-2);
}

/* Spacing is charged per code point and is not scaled with the font. Whether
 * the final character also carries spacing is covered end to end by
 * clay_text_box_matches_drawn_width, so these checks use differences. */
static float spacing_added(const char *text, uint16_t size, uint16_t spacing)
{
    return measure(text, 0, size, spacing).width - measure(text, 0, size, 0).width;
}

static void letter_spacing_per_code_point_unscaled(void)
{
    setup();
    float one = spacing_added("A", 10, 5);
    CHECK_NEAR(spacing_added("AB", 10, 5) - one, 5, 1e-5);
    CHECK_NEAR(spacing_added("ABA", 10, 5) - one, 10, 1e-5);
    CHECK_NEAR(spacing_added("AB", 20, 5), spacing_added("AB", 10, 5), 1e-5);
    /* Multibyte characters count once, not once per byte. */
    CHECK_NEAR(spacing_added("\xc3\xa9\xe2\x82\xac", 10, 1), spacing_added("AB", 10, 1), 1e-5);
}

static void multibyte_code_points(void)
{
    setup();
    CHECK_NEAR(measure("\xc3\xa9", 0, 10, 0).width, 4, 1e-6);
    CHECK_NEAR(measure("\xe2\x82\xac", 0, 10, 0).width, 8, 1e-6);
    CHECK_NEAR(measure("\xf0\x9f\x98\x80", 0, 10, 0).width, 16, 1e-6);
    CHECK_NEAR(measure("A\xc3\xa9" "B", 0, 10, 0).width, 1 + 4 + 2, 1e-6);
}

static void missing_glyph_uses_replacement(void)
{
    setup();
    CHECK_NEAR(measure("Z", 0, 10, 0).width, 32, 1e-6);
    CHECK_NEAR(measure("AZB", 0, 10, 0).width, 1 + 32 + 2, 1e-6);
    /* Below the first table entry and between entries. */
    CHECK_NEAR(measure("\x01", 0, 10, 0).width, 32, 1e-6);
    CHECK_NEAR(measure("\xc2\xa0", 0, 10, 0).width, 32, 1e-6);
    /* Invalid UTF-8 measures as replacement characters. A truncated
     * sequence is one replacement. */
    CHECK_NEAR(measure("\xff", 0, 10, 0).width, 32, 1e-6);
    CHECK_NEAR(measure("\xe2\x82", 0, 10, 0).width, 32, 1e-6);
}

static void missing_glyph_without_replacement_has_no_width(void)
{
    setup();
    CHECK_NEAR(measure("Z", 1, 10, 0).width, 0, 1e-6);
    CHECK_NEAR(measure("AZB", 1, 10, 0).width, 3, 1e-6);
    CHECK_NEAR(measure("Z", 1, 10, 0).height, 12, 1e-6);
}

static void glyph_lookup_hits_table_edges(void)
{
    setup();
    /* ' ' is the first entry, U+1F600 the last; every entry must be found. */
    for (int i = 0; i < TEST_COUNT(test_glyphs); ++i)
        CHECK_MSG(glase_glyph(&fonts[0], test_glyphs[i].codepoint) == &test_glyphs[i],
                  "U+%04X not found", (unsigned)test_glyphs[i].codepoint);
    CHECK(glase_glyph(&fonts[0], 0) == NULL);
    CHECK(glase_glyph(&fonts[0], 'C') == NULL);
    CHECK(glase_glyph(&fonts[0], 0x10ffff) == NULL);
    Glase_Font one = {1, 10, 12, test_glyphs + 1, 1};
    CHECK(glase_glyph(&one, 'A') == &test_glyphs[1]);
    CHECK(glase_glyph(&one, 'B') == NULL);
}

static void unusable_font_id_measures_zero(void)
{
    setup();
    Clay_Dimensions d = measure("AB", 2, 10, 0);
    CHECK_NEAR(d.width, 0, 0);
    CHECK_NEAR(d.height, 0, 0);
    d = measure("AB", 65535, 10, 0);
    CHECK_NEAR(d.width, 0, 0);
    glase_set_fonts(&renderer, NULL, 0);
    d = measure("AB", 0, 10, 0);
    CHECK_NEAR(d.width + d.height, 0, 0);
}

static void zero_font_size_measures_zero(void)
{
    setup();
    Clay_Dimensions d = measure("AB", 0, 0, 3);
    CHECK_NEAR(d.width + d.height, 0, 0);
}

static void empty_or_null_text_has_line_height(void)
{
    setup();
    Clay_TextElementConfig config = test_text_config(0, 20, 3);
    Clay_Dimensions d = glase_measure_text(test_slice("", 0), &config, &renderer);
    CHECK_NEAR(d.width, 0, 0);
    CHECK_NEAR(d.height, 24, 1e-5);
    d = glase_measure_text(test_slice(NULL, 5), &config, &renderer);
    CHECK_NEAR(d.width, 0, 0);
    CHECK_NEAR(d.height, 24, 1e-5);
    d = glase_measure_text(test_slice("AB", -1), &config, &renderer);
    CHECK_NEAR(d.width, 0, 0);
}

static void malformed_fonts_are_rejected(void)
{
    setup();
    Glase_Font bad[6];
    for (int i = 0; i < 6; ++i)
        bad[i] = test_font();
    bad[0].glyphs = NULL;
    bad[1].glyph_count = 0;
    bad[2].glyph_count = -3;
    bad[3].nominal_size = 0;
    bad[4].line_height = 0;
    bad[5].nominal_size = NAN;
    glase_set_fonts(&renderer, bad, 6);
    for (uint16_t id = 0; id < 6; ++id) {
        Clay_Dimensions d = measure("AB", id, 10, 0);
        CHECK_MSG(d.width == 0 && d.height == 0, "font %u measured %gx%g", id,
                  (double)d.width, (double)d.height);
    }
}

static void set_fonts_clears_on_null_or_nonpositive_count(void)
{
    setup();
    CHECK_INT(renderer.font_count, 2);
    glase_set_fonts(&renderer, fonts, 0);
    CHECK_INT(renderer.font_count, 0);
    glase_set_fonts(&renderer, fonts, -1);
    CHECK_INT(renderer.font_count, 0);
    glase_set_fonts(&renderer, NULL, 4);
    CHECK_INT(renderer.font_count, 0);
    CHECK_NEAR(measure("AB", 0, 10, 0).width, 0, 0);
    glase_set_fonts(&renderer, fonts, 1);
    CHECK_NEAR(measure("AB", 0, 10, 0).width, 3, 1e-6);
    CHECK_NEAR(measure("AB", 1, 10, 0).width, 0, 0);
}

static void measurement_issues_no_gl_calls(void)
{
    setup();
    fake_gl_reset_log();
    measure("A\xc3\xa9Z \xff", 0, 17, 2);
    measure("", 0, 17, 2);
    measure("AB", 9, 17, 2);
    CHECK_INT(fake_gl.calls, 0);
}

/* Lay out one text element with Clay and return its box width. */
static float clay_box_width(const char *text, uint16_t spacing)
{
    uint32_t capacity = Clay_MinMemorySize();
    void *memory = malloc(capacity);
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, memory),
                    test_size(1000, 100), (Clay_ErrorHandler){0});
    Clay_SetMeasureTextFunction(glase_measure_text, &renderer);
    Clay_BeginLayout();
    Clay_String string = {false, (int32_t)strlen(text), text};
    CLAY({.id = CLAY_ID("root")}) {
        CLAY_TEXT(string, CLAY_TEXT_CONFIG({.fontSize = 20, .letterSpacing = spacing}));
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    float width = -1;
    int texts = 0;
    for (int i = 0; i < commands.length; ++i) {
        if (commands.internalArray[i].commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
            ++texts;
            width = commands.internalArray[i].boundingBox.width;
        }
    }
    CHECK_INT(texts, 1);
    Clay_SetCurrentContext(NULL);
    free(memory);
    return width;
}

static void clay_text_box_matches_drawn_width(void)
{
    /* End to end: Clay lays out text measured by GLASE, and the resulting
     * text box should span what glase_draw puts on screen: the scaled
     * advances plus one letterSpacing between each pair of characters.
     *
     * Clay v0.14 expects the measure callback to include spacing after every
     * character. It measures each word separately, adds spacing between
     * words, and subtracts one letterSpacing from each finished line
     * (clay.h, Clay__MeasureTextCached and the wrapped-line pass).
     * glase_measure_text counts spacing only between characters, so with
     * letterSpacing > 0 Clay's box comes out narrower than the drawn text by
     * one letterSpacing for every word and every space on the line. Counting
     * spacing after every code point in glase_measure_text would match. */
    setup();
    struct { const char *text; uint16_t spacing; float drawn; } cases[] = {
        {"ABAB", 0, 12},                 /* control: no spacing */
        {"AB AB", 0, 140},               /* control: no spacing, two words */
        {"ABAB", 1, 12 + 3},
        {"AB AB", 1, 140 + 4},
        {"AB AB AB", 2, 140 + 128 + 6 + 7 * 2},
    };
    for (int i = 0; i < TEST_COUNT(cases); ++i) {
        float box = clay_box_width(cases[i].text, cases[i].spacing);
        CHECK_MSG(fabs(box - cases[i].drawn) < 1e-3,
                  "\"%s\" spacing %u: Clay box %g wide, glyphs span %g", cases[i].text,
                  cases[i].spacing, (double)box, (double)cases[i].drawn);
    }
}

/* ---- Wrapped text alignment with letter spacing (HID-32) ------------------
 *
 * Clay v0.14 positions each wrapped line from a width it computes itself:
 * the sum of its cached word widths plus one letterSpacing per word, minus
 * one letterSpacing (clay.h, the wrapped-line pass in
 * Clay__CalculateFinalLayout). Its unwrapped pass, which PR 13 matched, adds
 * no per-word spacing. So for a wrapped line Clay's box is wider than the
 * text GLASE draws by a multiple of letterSpacing. Left-aligned lines start
 * at the box's left edge and look right; centered and right-aligned lines
 * shift left by half or all of the excess. No measurement callback can match
 * both passes, so the fix belongs in Clay: nicbarker/clay PR 642 removes the
 * per-word spacing and makes this test place every line within a pixel.
 *
 * This test forces wrapping with deterministic metrics at spacing 0, 3 and 6
 * and checks every alignment in framebuffer pixels:
 *  - GLASE draws each line at its box's left edge with its natural width.
 *  - Left alignment, and every alignment at spacing 0, is within a pixel.
 *  - Centered and right-aligned lines are within a pixel, or, with Clay
 *    v0.14, off by exactly the excess in Clay's box. Build with
 *    GLASE_TEST_STRICT_WRAP to fail on that known Clay defect too, for
 *    example when trying a newer Clay.
 */

static const Glase_Glyph wrap_glyphs[] = {
    {' ', 5, 0, 0, 0, 0, 0, 0, 0, 0},
    {'A', 10, 0, 0, 10, 10, 0, 0, 1, 1},
    {'B', 10, 0, 0, 10, 10, 0, 0, 1, 1},
    {0xfffd, 10, 0, 0, 10, 10, 0, 0, 1, 1},
};

static int wrap_known_clay_defects;

static void check_wrapped_alignment(Glase_Renderer *draw_renderer, uint16_t spacing,
                                    Clay_TextAlignment alignment)
{
    /* Layout units map 1:1 to framebuffer pixels. */
    const float container_x = 20, container_width = 100, size = 200;
    const char *text = "AB AB AB AB AB";
    uint32_t capacity = Clay_MinMemorySize();
    void *memory = malloc(capacity);
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, memory),
                    test_size(size, size), (Clay_ErrorHandler){0});
    Clay_SetMeasureTextFunction(glase_measure_text, draw_renderer);
    Clay_BeginLayout();
    Clay_String string = {false, (int32_t)strlen(text), text};
    CLAY({.id = CLAY_ID("root"), .layout = {.padding = {(uint16_t)container_x, 0, 0, 0}}}) {
        CLAY({.id = CLAY_ID("column"),
              .layout = {.sizing = {CLAY_SIZING_FIXED(container_width), CLAY_SIZING_FIT(0)}}}) {
            CLAY_TEXT(string, CLAY_TEXT_CONFIG({.fontSize = 10, .letterSpacing = spacing,
                                                .textAlignment = alignment,
                                                .textColor = {255, 255, 255, 255}}));
        }
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();

    static const char *names[] = {"left", "center", "right"};
    int lines = 0;
    for (int i = 0; i < commands.length; ++i) {
        const Clay_RenderCommand *command = &commands.internalArray[i];
        if (command->commandType != CLAY_RENDER_COMMAND_TYPE_TEXT)
            continue;
        ++lines;
        Clay_TextRenderData line = command->renderData.text;
        Clay_BoundingBox box = command->boundingBox;

        fake_gl_reset_log();
        glase_draw(draw_renderer, test_commands((Clay_RenderCommand *)command, 1),
                   test_size(size, size), (int)size, (int)size);
        float lo = 1e9f, hi = -1e9f;
        for (int d = 0; d < fake_gl.draw_count; ++d) {
            float x = fake_gl.draws[d].rectangle[0];
            float right = x + fake_gl.draws[d].rectangle[2];
            lo = x < lo ? x : lo;
            hi = right > hi ? right : hi;
        }
        CHECK(fake_gl.draw_count > 0);

        /* GLASE's side: natural width at the box's left edge. */
        Clay_TextElementConfig config = test_text_config(0, line.fontSize, spacing);
        float natural = glase_measure_text(line.stringContents, &config, draw_renderer).width -
                        spacing;
        CHECK_MSG(fabs(lo - box.x) < 1e-3, "spacing %u %s: ink starts at %g, box at %g",
                  spacing, names[alignment], (double)lo, (double)box.x);
        CHECK_MSG(fabs((hi - lo) - natural) < 1e-3,
                  "spacing %u %s: ink %g wide, natural width %g", spacing,
                  names[alignment], (double)(hi - lo), (double)natural);

        float error = alignment == CLAY_TEXT_ALIGN_LEFT ? lo - container_x :
                      alignment == CLAY_TEXT_ALIGN_CENTER ?
                          (lo + hi) / 2 - (container_x + container_width / 2) :
                          hi - (container_x + container_width);
        if (fabs(error) <= 1.0f)
            continue;
        /* Clay v0.14's wrapped-line excess, and the shift it causes. */
        float excess = box.width - natural;
        float shift = alignment == CLAY_TEXT_ALIGN_CENTER ? -excess / 2 : -excess;
        bool known = alignment != CLAY_TEXT_ALIGN_LEFT && spacing > 0 && excess > 0 &&
                     fabs(error - shift) < 1e-3;
#ifdef GLASE_TEST_STRICT_WRAP
        known = false;
#endif
        if (known) {
            ++wrap_known_clay_defects;
            continue;
        }
        CHECK_MSG(false, "spacing %u %s line \"%.*s\": off by %g px (Clay box excess %g)",
                  spacing, names[alignment], (int)line.stringContents.length,
                  line.stringContents.chars, (double)error, (double)excess);
    }
    CHECK_MSG(lines >= 2, "spacing %u %s: expected a forced wrap, got %d line(s)", spacing,
              names[alignment], lines);
    Clay_SetCurrentContext(NULL);
    free(memory);
}

static void wrapped_lines_align_with_letter_spacing(void)
{
    fake_gl_install();
    Glase_Renderer draw_renderer = fake_renderer();
    Glase_Font font = {7, 10.0f, 12.0f, wrap_glyphs, TEST_COUNT(wrap_glyphs)};
    glase_set_fonts(&draw_renderer, &font, 1);
    wrap_known_clay_defects = 0;
    static const uint16_t spacings[] = {0, 3, 6};
    for (int i = 0; i < TEST_COUNT(spacings); ++i) {
        check_wrapped_alignment(&draw_renderer, spacings[i], CLAY_TEXT_ALIGN_LEFT);
        check_wrapped_alignment(&draw_renderer, spacings[i], CLAY_TEXT_ALIGN_CENTER);
        check_wrapped_alignment(&draw_renderer, spacings[i], CLAY_TEXT_ALIGN_RIGHT);
    }
    if (wrap_known_clay_defects)
        printf("note: %d wrapped line(s) misplaced by Clay's wrapped-line width "
               "(known Clay v0.14 defect, nicbarker/clay PR 642)\n", wrap_known_clay_defects);
    glase_destroy(&draw_renderer);
}

int main(void)
{
    CHECK_RUN(width_is_sum_of_advances_at_nominal_size);
    CHECK_RUN(scales_by_font_size_over_nominal);
    CHECK_RUN(letter_spacing_per_code_point_unscaled);
    CHECK_RUN(multibyte_code_points);
    CHECK_RUN(missing_glyph_uses_replacement);
    CHECK_RUN(missing_glyph_without_replacement_has_no_width);
    CHECK_RUN(glyph_lookup_hits_table_edges);
    CHECK_RUN(unusable_font_id_measures_zero);
    CHECK_RUN(zero_font_size_measures_zero);
    CHECK_RUN(empty_or_null_text_has_line_height);
    CHECK_RUN(malformed_fonts_are_rejected);
    CHECK_RUN(set_fonts_clears_on_null_or_nonpositive_count);
    CHECK_RUN(measurement_issues_no_gl_calls);
    CHECK_RUN(clay_text_box_matches_drawn_width);
    CHECK_RUN(wrapped_lines_align_with_letter_spacing);
    return check_finish("measure");
}
