/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <glad/gl.h>

#include "font.h"

bool workbench_load_font(const char *path, Glase_Font *font,
                         Glase_Glyph glyphs[WORKBENCH_GLYPH_COUNT])
{
    enum { width = 1024, height = 256, nominal = 36 };
    FT_Library library;
    FT_Face face;
    if (FT_Init_FreeType(&library))
        return false;
    if (FT_New_Face(library, path, 0, &face)) {
        FT_Done_FreeType(library);
        return false;
    }

    unsigned char *atlas = calloc(width * height, 1);
    bool loaded = false;
    if (!atlas || FT_Set_Pixel_Sizes(face, 0, nominal))
        goto cleanup;

    float line_height = face->size->metrics.height / 64.0f;
    float ascent = face->size->metrics.ascender / 64.0f;
    int x = 1, y = 1, row_height = 0;
    for (int i = 0; i < WORKBENCH_GLYPH_COUNT; ++i) {
        unsigned int codepoint = (unsigned int)(32 + i);
        if (FT_Load_Char(face, codepoint, FT_LOAD_RENDER))
            goto cleanup;

        const FT_GlyphSlot slot = face->glyph;
        const FT_Bitmap *bitmap = &slot->bitmap;
        unsigned int glyph_width = bitmap->width, glyph_height = bitmap->rows;
        if (glyph_width > width - 2 || glyph_height > height - 2)
            goto cleanup;
        if (x + (int)glyph_width + 1 >= width) {
            x = 1;
            y += row_height + 2;
            row_height = 0;
        }
        if (y + (int)glyph_height + 1 >= height)
            goto cleanup;

        if (glyph_width && glyph_height) {
            if (bitmap->pixel_mode != FT_PIXEL_MODE_GRAY)
                goto cleanup;
            const unsigned char *top = bitmap->buffer;
            if (bitmap->pitch < 0)
                top += (glyph_height - 1) * (size_t)-bitmap->pitch;
            for (unsigned int row = 0; row < glyph_height; ++row)
                memcpy(atlas + (y + row) * width + x,
                       top + (ptrdiff_t)row * bitmap->pitch, glyph_width);
        }

        glyphs[i] = (Glase_Glyph){
            .codepoint = codepoint, .advance = slot->advance.x / 64.0f,
            .offset_x = (float)slot->bitmap_left, .offset_y = ascent - slot->bitmap_top,
            .width = (float)glyph_width, .height = (float)glyph_height,
            .u0 = (float)x / width, .v0 = (float)y / height,
            .u1 = (float)(x + glyph_width) / width, .v1 = (float)(y + glyph_height) / height
        };
        x += (int)glyph_width + 2;
        if ((int)glyph_height > row_height)
            row_height = (int)glyph_height;
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
    glBindTexture(GL_TEXTURE_2D, 0);
    loaded = texture != 0 && glGetError() == GL_NO_ERROR;
    if (loaded)
        *font = (Glase_Font){texture, nominal, line_height, glyphs, WORKBENCH_GLYPH_COUNT};
    else if (texture)
        glDeleteTextures(1, &texture);

cleanup:
    free(atlas);
    FT_Done_Face(face);
    FT_Done_FreeType(library);
    return loaded;
}
