/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Private GLASE implementation header: the Fontconfig and FreeType system font backend.
 * Implements the backend contract documented in system_font.h, which
 * includes this file.
 */
#ifndef GLASE_DETAIL_SYSTEM_FONT_H
#error "glase/detail/system_font_linux.h is private. Include glase.h with GLASE_IMPLEMENTATION and GLASE_ENABLE_SYSTEM_FONTS defined."
#endif

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

typedef struct Glase_System_Source {
    FcPattern *match;
    FT_Library library;
    FT_Face face;
    float ascent, line_height;
} Glase_System_Source;

static bool glase_open_system_source(Glase_System_Source *source)
{
    FcConfig *config = FcInitLoadConfigAndFonts();
    if (!config)
        return false;
    FcPattern *query = FcNameParse((const FcChar8 *)"sans-serif:style=Regular");
    if (!query) {
        FcConfigDestroy(config);
        return false;
    }
    FcConfigSubstitute(config, query, FcMatchPattern);
    FcDefaultSubstitute(query);
    FcResult result;
    FcPattern *match = FcFontMatch(config, query, &result);
    FcPatternDestroy(query);
    FcConfigDestroy(config);
    if (!match)
        return false;

    FcChar8 *path;
    int index;
    FT_Library library;
    if (FcPatternGetString(match, FC_FILE, 0, &path) != FcResultMatch ||
        FcPatternGetInteger(match, FC_INDEX, 0, &index) != FcResultMatch ||
        FT_Init_FreeType(&library)) {
        FcPatternDestroy(match);
        return false;
    }
    FT_Face face = NULL;
    if (FT_New_Face(library, (const char *)path, index, &face) ||
        FT_Set_Pixel_Sizes(face, 0, GLASE_SYSTEM_FONT_SIZE)) {
        if (face)
            FT_Done_Face(face);
        FT_Done_FreeType(library);
        FcPatternDestroy(match);
        return false;
    }
    source->match = match;
    source->library = library;
    source->face = face;
    source->ascent = face->size->metrics.ascender / 64.0f;
    source->line_height = face->size->metrics.height / 64.0f;
    return true;
}

static void glase_close_system_source(Glase_System_Source *source)
{
    FT_Done_Face(source->face);
    FT_Done_FreeType(source->library);
    FcPatternDestroy(source->match);
}

static bool glase_system_glyph(Glase_System_Source *source, Glase_Glyph *glyph,
                              unsigned char *pixels, int stride)
{
    FT_UInt index = FT_Get_Char_Index(source->face, glyph->codepoint);
    if (!index || FT_Load_Glyph(source->face, index, FT_LOAD_RENDER | FT_LOAD_NO_BITMAP))
        return false;
    FT_GlyphSlot slot = source->face->glyph;
    const FT_Bitmap *bitmap = &slot->bitmap;
    if (bitmap->width > GLASE_SYSTEM_GLYPH_MAX || bitmap->rows > GLASE_SYSTEM_GLYPH_MAX ||
        (bitmap->width && bitmap->rows && bitmap->pixel_mode != FT_PIXEL_MODE_GRAY))
        return false;

    glyph->advance = slot->advance.x / 64.0f;
    glyph->offset_x = (float)slot->bitmap_left;
    glyph->offset_y = source->ascent - slot->bitmap_top;
    glyph->width = (float)bitmap->width;
    glyph->height = (float)bitmap->rows;
    if (!bitmap->width || !bitmap->rows)
        return true;

    const unsigned char *row = bitmap->buffer;
    if (bitmap->pitch < 0)
        row += (bitmap->rows - 1) * (size_t)-bitmap->pitch;
    for (unsigned int y = 0; y < bitmap->rows; ++y) {
        for (unsigned int x = 0; x < bitmap->width; ++x)
            pixels[y * stride + x] = row[x];
        if (y + 1 < bitmap->rows)
            row += bitmap->pitch;
    }
    return true;
}
