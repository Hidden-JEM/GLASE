/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Private GLASE implementation header: the optional system font atlas.
 *
 * Included by glase.h after renderer.h and text.h when GLASE_IMPLEMENTATION
 * and GLASE_ENABLE_SYSTEM_FONTS are defined. Uses glase_error (renderer.h),
 * glase_set_fonts, glase_measure_text and GLASE_REPLACEMENT_CODEPOINT
 * (text.h), calloc and free (<stdlib.h>), and GLAD.
 *
 * Platform backend contract
 * -------------------------
 * system_font_windows.h (GDI) and system_font_linux.h (Fontconfig and
 * FreeType) each define, as static functions and types:
 *
 *   typedef struct Glase_System_Source { ...; float ascent, line_height; }
 *       The opened font at GLASE_SYSTEM_FONT_SIZE pixels. ascent is the
 *       distance from the top of the line to the baseline and line_height the
 *       distance between baselines, both in pixels and positive. The rest is
 *       backend state.
 *
 *   bool glase_open_system_source(Glase_System_Source *source)
 *       Find the platform UI font and open it at GLASE_SYSTEM_FONT_SIZE. On
 *       success the caller owns the source and must close it. On failure
 *       nothing is left to release.
 *
 *   void glase_close_system_source(Glase_System_Source *source)
 *       Release everything the source holds.
 *
 *   bool glase_system_glyph(Glase_System_Source *source, Glase_Glyph *glyph,
 *                           unsigned char *pixels, int stride)
 *       glyph->codepoint is set on entry; the rest is zero. Fill advance,
 *       offset_x, offset_y (from the pen and the top of the line, using
 *       ascent), width and height, all in pixels. Return false if the font
 *       has no glyph for the code point or it doesn't fit. A blank glyph
 *       such as a space returns true with its advance and zero width and
 *       height, and writes no pixels.
 *       pixels points at the top-left texel the glyph may write, inside its
 *       atlas cell, and is borrowed for the call. stride is the atlas row
 *       length in bytes. Write 8-bit coverage (0 to 255) row by row, top row
 *       first, to at most GLASE_SYSTEM_GLYPH_MAX x GLASE_SYSTEM_GLYPH_MAX
 *       texels; reject larger glyphs. Leave the rest of the cell untouched.
 *       The atlas starts zeroed. The caller sets the UVs.
 */

#ifndef GLASE_IMPLEMENTATION_INCLUDED
#error "glase/detail/system_font.h is private. Include glase.h with GLASE_IMPLEMENTATION defined."
#endif
#ifndef GLASE_DETAIL_TEXT_H
#error "glase/detail/system_font.h requires glase/detail/text.h. Include glase.h instead."
#endif
#define GLASE_DETAIL_SYSTEM_FONT_H

/* The atlas holds one glyph per cell: printable ASCII, then Latin-1 from
 * U+00A0 (including U+00AD, which most fonts render blank or skip), then
 * U+FFFD. Code points stay sorted, as Glase_Font requires.
 */
enum {
    GLASE_SYSTEM_FONT_SIZE = 32,          /* rasterization size in pixels */
    GLASE_SYSTEM_ASCII_FIRST = 0x20,
    GLASE_SYSTEM_ASCII_LAST = 0x7e,
    GLASE_SYSTEM_LATIN1_FIRST = 0xa0,
    GLASE_SYSTEM_LATIN1_LAST = 0xff,
    GLASE_SYSTEM_ASCII_COUNT = GLASE_SYSTEM_ASCII_LAST - GLASE_SYSTEM_ASCII_FIRST + 1,
    GLASE_SYSTEM_LATIN1_COUNT = GLASE_SYSTEM_LATIN1_LAST - GLASE_SYSTEM_LATIN1_FIRST + 1,
    /* ASCII, Latin-1, and the replacement glyph. */
    GLASE_SYSTEM_GLYPH_COUNT = GLASE_SYSTEM_ASCII_COUNT + GLASE_SYSTEM_LATIN1_COUNT + 1,

    GLASE_SYSTEM_CELL = 64,               /* square cell size in texels */
    /* Blank texels around each glyph so linear filtering never samples a
     * neighbor. A glyph is written at (cell + padding) and may use the cell
     * minus padding on both sides.
     */
    GLASE_SYSTEM_CELL_PADDING = 1,
    GLASE_SYSTEM_GLYPH_MAX = GLASE_SYSTEM_CELL - 2 * GLASE_SYSTEM_CELL_PADDING,
    GLASE_SYSTEM_COLUMNS = 16,
    GLASE_SYSTEM_ROWS = (GLASE_SYSTEM_GLYPH_COUNT + GLASE_SYSTEM_COLUMNS - 1) / GLASE_SYSTEM_COLUMNS,
    GLASE_SYSTEM_ATLAS_WIDTH = GLASE_SYSTEM_CELL * GLASE_SYSTEM_COLUMNS,
    GLASE_SYSTEM_ATLAS_HEIGHT = GLASE_SYSTEM_CELL * GLASE_SYSTEM_ROWS
};

/* The code point stored in atlas cell <index>, in ascending order. */
static uint32_t glase_system_codepoint(int index)
{
    if (index < GLASE_SYSTEM_ASCII_COUNT)
        return (uint32_t)(GLASE_SYSTEM_ASCII_FIRST + index);
    index -= GLASE_SYSTEM_ASCII_COUNT;
    if (index < GLASE_SYSTEM_LATIN1_COUNT)
        return (uint32_t)(GLASE_SYSTEM_LATIN1_FIRST + index);
    return GLASE_REPLACEMENT_CODEPOINT;
}

typedef struct Glase_System_Font {
    /* The renderer stores a pointer to this first member. */
    Glase_Font font;
    Glase_Glyph glyphs[GLASE_SYSTEM_GLYPH_COUNT];
} Glase_System_Font;

static void glase_release_system_font(Glase_Renderer *renderer)
{
    if (!renderer->system_font)
        return;

    Glase_System_Font *system = (Glase_System_Font *)renderer->system_font;
    renderer->system_font = NULL;
    glDeleteTextures(1, &system->font.texture);
    free(system);
}

#if defined(_WIN32)
#include "system_font_windows.h"
#elif defined(__linux__)
#include "system_font_linux.h"
#else
#error "GLASE system fonts are supported on Windows and Linux. Forks are welcome to add support for other platforms."
#endif

static GLuint glase_upload_system_atlas(const unsigned char *pixels)
{
    GLint texture, pbo, alignment, row_length, skip_pixels, skip_rows;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row_length);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &skip_pixels);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &skip_rows);

    GLuint atlas = 0;
    glGenTextures(1, &atlas);
    if (!atlas)
        return 0;
    glBindTexture(GL_TEXTURE_2D, atlas);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, GLASE_SYSTEM_ATLAS_WIDTH,
                 GLASE_SYSTEM_ATLAS_HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    GLint uploaded_width = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploaded_width);

    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, skip_pixels);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, skip_rows);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)pbo);
    glBindTexture(GL_TEXTURE_2D, (GLuint)texture);
    if (uploaded_width != GLASE_SYSTEM_ATLAS_WIDTH) {
        glDeleteTextures(1, &atlas);
        return 0;
    }
    return atlas;
}

/* The atlas must end with U+FFFD. If the font has no glyph for it, reuse
 * '?', which shares that cell's pixels. Returns false if neither exists.
 * The glyph array has room for GLASE_SYSTEM_GLYPH_COUNT entries.
 */
static bool glase_ensure_replacement_glyph(Glase_Glyph *glyphs, int *count)
{
    if (*count && glyphs[*count - 1].codepoint == GLASE_REPLACEMENT_CODEPOINT)
        return true;
    for (int i = 0; i < *count; ++i) {
        if (glyphs[i].codepoint == '?') {
            glyphs[*count] = glyphs[i];
            glyphs[(*count)++].codepoint = GLASE_REPLACEMENT_CODEPOINT;
            return true;
        }
    }
    return false;
}

static bool glase_build_system_font(Glase_Renderer *renderer, char *error, int capacity)
{
    Glase_System_Source source;
    if (!glase_open_system_source(&source))
        return glase_error(error, capacity, "Could not load an installed system UI font.");

    Glase_System_Font *system = (Glase_System_Font *)calloc(1, sizeof(*system));
    unsigned char *pixels = (unsigned char *)calloc(GLASE_SYSTEM_ATLAS_WIDTH,
                                                   GLASE_SYSTEM_ATLAS_HEIGHT);
    if (!system || !pixels) {
        free(system);
        free(pixels);
        glase_close_system_source(&source);
        return glase_error(error, capacity, "Could not allocate the system font atlas.");
    }

    int count = 0;
    for (int i = 0; i < GLASE_SYSTEM_GLYPH_COUNT; ++i) {
        Glase_Glyph glyph = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        glyph.codepoint = glase_system_codepoint(i);
        int x = (i % GLASE_SYSTEM_COLUMNS) * GLASE_SYSTEM_CELL + GLASE_SYSTEM_CELL_PADDING;
        int y = (i / GLASE_SYSTEM_COLUMNS) * GLASE_SYSTEM_CELL + GLASE_SYSTEM_CELL_PADDING;
        if (!glase_system_glyph(&source, &glyph, pixels + y * GLASE_SYSTEM_ATLAS_WIDTH + x,
                                GLASE_SYSTEM_ATLAS_WIDTH))
            continue;
        glyph.u0 = (float)x / (float)GLASE_SYSTEM_ATLAS_WIDTH;
        glyph.v0 = (float)y / (float)GLASE_SYSTEM_ATLAS_HEIGHT;
        glyph.u1 = (x + glyph.width) / (float)GLASE_SYSTEM_ATLAS_WIDTH;
        glyph.v1 = (y + glyph.height) / (float)GLASE_SYSTEM_ATLAS_HEIGHT;
        system->glyphs[count++] = glyph;
    }
    float line_height = source.line_height;
    glase_close_system_source(&source);

    if (!glase_ensure_replacement_glyph(system->glyphs, &count) || !(line_height > 0)) {
        free(pixels);
        free(system);
        return glase_error(error, capacity, "The system font has no usable replacement glyph.");
    }

    GLuint atlas = glase_upload_system_atlas(pixels);
    free(pixels);
    if (!atlas) {
        free(system);
        return glase_error(error, capacity, "Could not upload the system font atlas.");
    }
    Glase_Font font = {atlas, GLASE_SYSTEM_FONT_SIZE, line_height, system->glyphs, count};
    system->font = font;
    renderer->system_font = &system->font;
    return true;
}

bool glase_use_system_font(Glase_Renderer *renderer, char *error, int error_capacity)
{
    if (!renderer || !renderer->program || !Clay_GetCurrentContext())
        return glase_error(error, error_capacity, "Initialize GLASE and Clay before selecting a system font.");
    if (!renderer->system_font && !glase_build_system_font(renderer, error, error_capacity))
        return false;
    glase_set_fonts(renderer, renderer->system_font, 1);
    Clay_SetMeasureTextFunction(glase_measure_text, renderer);
    Clay_ResetMeasureTextCache();
    return true;
}
