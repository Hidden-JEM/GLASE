/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* System font glyph extraction, per platform backend (FreeType on Linux, GDI
 * on Windows), without a GPU:
 *  - blank glyphs (U+0020, U+00A0) are kept with their advance, an empty box
 *    and no pixels, so text measures with a real space (HID-35)
 *  - visible glyphs fit their atlas cell and write coverage
 *  - every printable ASCII and Latin-1 code point except U+00AD is extracted
 *  - the atlas layout follows from its named ranges and cell sizes, and a
 *    font without U+FFFD falls back to '?' (HID-30)
 */
#define GLASE_ENABLE_SYSTEM_FONTS
#include "../common/unit_prelude.h"

enum { SENTINEL = 0x5a, STRIDE = GLASE_SYSTEM_CELL };

static Glase_System_Source source;
static unsigned char cell[GLASE_SYSTEM_CELL * GLASE_SYSTEM_CELL];

static bool extract(uint32_t codepoint, Glase_Glyph *glyph)
{
    memset(glyph, 0, sizeof(*glyph));
    glyph->codepoint = codepoint;
    memset(cell, SENTINEL, sizeof(cell));
    return glase_system_glyph(&source, glyph, cell, STRIDE);
}

static int cell_untouched(void)
{
    for (size_t i = 0; i < sizeof(cell); ++i)
        if (cell[i] != SENTINEL)
            return 0;
    return 1;
}

static void blank_glyphs_keep_advance_without_pixels(void)
{
    static const uint32_t blanks[] = {0x20, 0xa0};
    for (int i = 0; i < 2; ++i) {
        Glase_Glyph glyph;
        bool ok = extract(blanks[i], &glyph);
        CHECK_MSG(ok, "U+%04X was not extracted", (unsigned)blanks[i]);
        if (!ok)
            continue;
        CHECK_MSG(glyph.advance > 0, "U+%04X advance %g", (unsigned)blanks[i], glyph.advance);
        CHECK_NEAR(glyph.width, 0, 0);
        CHECK_NEAR(glyph.height, 0, 0);
        CHECK_MSG(cell_untouched(), "U+%04X wrote pixels", (unsigned)blanks[i]);
    }
}

static void visible_glyphs_fit_their_cell(void)
{
    Glase_Glyph glyph;
    CHECK(extract('H', &glyph));
    CHECK(glyph.advance > 0);
    CHECK(glyph.width > 0 && glyph.width <= GLASE_SYSTEM_GLYPH_MAX);
    CHECK(glyph.height > 0 && glyph.height <= GLASE_SYSTEM_GLYPH_MAX);
    int lit = 0;
    for (int y = 0; y < (int)glyph.height; ++y)
        for (int x = 0; x < (int)glyph.width; ++x)
            lit += cell[y * STRIDE + x] != SENTINEL && cell[y * STRIDE + x] > 0;
    CHECK_MSG(lit > 0, "'H' wrote no coverage");
    /* Nothing outside the glyph box. */
    int outside = 0;
    for (int y = 0; y < GLASE_SYSTEM_CELL; ++y)
        for (int x = 0; x < GLASE_SYSTEM_CELL; ++x)
            if ((x >= (int)glyph.width || y >= (int)glyph.height) && cell[y * STRIDE + x] != SENTINEL)
                ++outside;
    CHECK_INT(outside, 0);
}

static void extracts_printable_ascii_and_latin1(void)
{
    int missing = 0;
    for (uint32_t c = 0x20; c <= 0xff; ++c) {
        /* U+00AD SOFT HYPHEN is an invisible format character that some UI
         * fonts omit; render.system_font skips it too. */
        if ((c > 0x7e && c < 0xa0) || c == 0xad)
            continue;
        Glase_Glyph glyph;
        if (!extract(c, &glyph)) {
            fprintf(stderr, "    system font lacks U+%04X\n", (unsigned)c);
            ++missing;
        }
    }
    CHECK_INT(missing, 0);
}

static void atlas_layout_follows_named_ranges(void)
{
    /* 95 ASCII + 96 Latin-1 + U+FFFD in 16 columns of 64-texel cells. */
    CHECK_INT(GLASE_SYSTEM_GLYPH_COUNT, 192);
    CHECK_INT(GLASE_SYSTEM_ROWS, 12);
    CHECK_INT(GLASE_SYSTEM_ATLAS_WIDTH, 1024);
    CHECK_INT(GLASE_SYSTEM_ATLAS_HEIGHT, 768);
    CHECK_INT(GLASE_SYSTEM_GLYPH_MAX, 62);
    /* The rows are just enough for every glyph. */
    CHECK(GLASE_SYSTEM_ROWS * GLASE_SYSTEM_COLUMNS >= GLASE_SYSTEM_GLYPH_COUNT);
    CHECK((GLASE_SYSTEM_ROWS - 1) * GLASE_SYSTEM_COLUMNS < GLASE_SYSTEM_GLYPH_COUNT);

    CHECK_INT(glase_system_codepoint(0), 0x20);
    CHECK_INT(glase_system_codepoint(GLASE_SYSTEM_ASCII_COUNT - 1), 0x7e);
    CHECK_INT(glase_system_codepoint(GLASE_SYSTEM_ASCII_COUNT), 0xa0);
    CHECK_INT(glase_system_codepoint(GLASE_SYSTEM_GLYPH_COUNT - 2), 0xff);
    CHECK_INT(glase_system_codepoint(GLASE_SYSTEM_GLYPH_COUNT - 1), GLASE_REPLACEMENT_CODEPOINT);
    int unsorted = 0;
    for (int i = 1; i < GLASE_SYSTEM_GLYPH_COUNT; ++i)
        unsorted += glase_system_codepoint(i - 1) >= glase_system_codepoint(i);
    CHECK_INT(unsorted, 0);
}

static void replacement_glyph_falls_back_to_question_mark(void)
{
    Glase_Glyph glyphs[GLASE_SYSTEM_GLYPH_COUNT];
    memset(glyphs, 0, sizeof glyphs);
    glyphs[0].codepoint = 'A';
    glyphs[1].codepoint = '?';
    glyphs[1].advance = 7;
    glyphs[1].u0 = 0.25f;
    int count = 2;
    CHECK(glase_ensure_replacement_glyph(glyphs, &count));
    CHECK_INT(count, 3);
    CHECK_INT(glyphs[2].codepoint, GLASE_REPLACEMENT_CODEPOINT);
    CHECK_NEAR(glyphs[2].advance, 7, 0);       /* reuses '?' and its cell */
    CHECK_NEAR(glyphs[2].u0, 0.25f, 0);

    /* Already present: unchanged. */
    CHECK(glase_ensure_replacement_glyph(glyphs, &count));
    CHECK_INT(count, 3);

    /* Neither U+FFFD nor '?': the atlas is rejected. */
    count = 1;
    CHECK(!glase_ensure_replacement_glyph(glyphs, &count));
    CHECK_INT(count, 1);
    count = 0;
    CHECK(!glase_ensure_replacement_glyph(glyphs, &count));
}

int main(void)
{
    CHECK_RUN(atlas_layout_follows_named_ranges);
    CHECK_RUN(replacement_glyph_falls_back_to_question_mark);
    if (!glase_open_system_source(&source)) {
        fprintf(stderr, "no system UI font available\n");
        return 77;
    }
    CHECK_RUN(blank_glyphs_keep_advance_without_pixels);
    CHECK_RUN(visible_glyphs_fit_their_cell);
    CHECK_RUN(extracts_printable_ascii_and_latin1);
    glase_close_system_source(&source);
    return check_finish("system_glyphs");
}
