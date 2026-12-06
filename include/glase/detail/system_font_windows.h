/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Private GLASE implementation header: the GDI system font backend.
 * Implements the backend contract documented in system_font.h, which
 * includes this file.
 */
#ifndef GLASE_DETAIL_SYSTEM_FONT_H
#error "glase/detail/system_font_windows.h is private. Include glase.h with GLASE_IMPLEMENTATION and GLASE_ENABLE_SYSTEM_FONTS defined."
#endif

#include <windows.h>

typedef struct Glase_System_Source {
    HDC dc;
    HFONT font;
    HGDIOBJ previous;
    float ascent, line_height;
} Glase_System_Source;

static bool glase_open_system_source(Glase_System_Source *source)
{
    NONCLIENTMETRICSW settings;
    settings.cbSize = sizeof(settings);
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, settings.cbSize, &settings, 0))
        return false;
    settings.lfMessageFont.lfHeight = -GLASE_SYSTEM_FONT_SIZE;
    settings.lfMessageFont.lfWidth = 0;
    settings.lfMessageFont.lfWeight = FW_NORMAL;
    settings.lfMessageFont.lfItalic = FALSE;
    settings.lfMessageFont.lfUnderline = FALSE;
    settings.lfMessageFont.lfStrikeOut = FALSE;

    HDC dc = CreateCompatibleDC(NULL);
    if (!dc)
        return false;
    HFONT font = CreateFontIndirectW(&settings.lfMessageFont);
    if (!font) {
        DeleteDC(dc);
        return false;
    }
    HGDIOBJ previous = SelectObject(dc, font);
    TEXTMETRICW metrics;
    if (!previous || previous == HGDI_ERROR || !GetTextMetricsW(dc, &metrics)) {
        DeleteDC(dc);
        DeleteObject(font);
        return false;
    }

    source->dc = dc;
    source->font = font;
    source->previous = previous;
    source->ascent = (float)metrics.tmAscent;
    source->line_height = (float)(metrics.tmHeight + metrics.tmExternalLeading);
    return true;
}

static void glase_close_system_source(Glase_System_Source *source)
{
    SelectObject(source->dc, source->previous);
    DeleteObject(source->font);
    DeleteDC(source->dc);
}

static bool glase_system_glyph(Glase_System_Source *source, Glase_Glyph *glyph,
                              unsigned char *pixels, int stride)
{
    WCHAR character = (WCHAR)glyph->codepoint;
    WORD index = 0xffff;
    if (GetGlyphIndicesW(source->dc, &character, 1, &index,
                         GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || index == 0xffff)
        return false;

    MAT2 transform = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GLYPHMETRICS metrics;
    const UINT format = GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX;
    /* Ask for the bitmap size first. A blank glyph such as a space has no
     * bitmap: this query returns 0 for it, while a call that passes a buffer
     * returns GDI_ERROR. */
    DWORD bytes = GetGlyphOutlineW(source->dc, index, format, &metrics, 0, NULL, &transform);
    if (bytes == GDI_ERROR)
        return false;

    glyph->advance = (float)metrics.gmCellIncX;
    glyph->offset_x = (float)metrics.gmptGlyphOrigin.x;
    glyph->offset_y = source->ascent - (float)metrics.gmptGlyphOrigin.y;
    if (!bytes) {
        /* GDI reports a 1x1 black box for a blank glyph. Nothing is drawn. */
        glyph->width = 0;
        glyph->height = 0;
        return true;
    }

    unsigned char bitmap[GLASE_SYSTEM_CELL * GLASE_SYSTEM_CELL];
    unsigned int row_bytes = (metrics.gmBlackBoxX + 3u) & ~3u;
    if (metrics.gmBlackBoxX > GLASE_SYSTEM_GLYPH_MAX || metrics.gmBlackBoxY > GLASE_SYSTEM_GLYPH_MAX ||
        bytes > sizeof(bitmap) || bytes < row_bytes * metrics.gmBlackBoxY)
        return false;
    if (GetGlyphOutlineW(source->dc, index, format, &metrics, bytes, bitmap,
                         &transform) == GDI_ERROR)
        return false;

    glyph->width = (float)metrics.gmBlackBoxX;
    glyph->height = (float)metrics.gmBlackBoxY;
    for (unsigned int y = 0; y < metrics.gmBlackBoxY; ++y)
        for (unsigned int x = 0; x < metrics.gmBlackBoxX; ++x)
            pixels[y * stride + x] = (unsigned char)(bitmap[y * row_bytes + x] * 255u / 64u);
    return true;
}
