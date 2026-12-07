/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Private GLASE implementation header: font registration, UTF-8 decoding,
 * glyph lookup, text measurement, and glyph drawing.
 *
 * Included by glase.h after renderer.h. Uses the renderer's uniform
 * locations and GLASE_TEXTURE_GLYPH (renderer.h) and GLAD.
 */
#ifndef GLASE_IMPLEMENTATION_INCLUDED
#error "glase/detail/text.h is private. Include glase.h with GLASE_IMPLEMENTATION defined."
#endif
#ifndef GLASE_DETAIL_RENDERER_H
#error "glase/detail/text.h requires glase/detail/renderer.h. Include glase.h instead."
#endif
#define GLASE_DETAIL_TEXT_H

/* U+FFFD: decoded for malformed UTF-8 and drawn for missing glyphs. */
#define GLASE_REPLACEMENT_CODEPOINT 0xfffdu

#ifndef NDEBUG
#include <assert.h>
#endif

void glase_set_fonts(Glase_Renderer *renderer, const Glase_Font *fonts, int count)
{
    renderer->fonts = fonts;
    renderer->font_count = fonts && count > 0 ? count : 0;
#ifndef NDEBUG
    for (int i = 0; i < renderer->font_count; ++i) {
        const Glase_Font *font = &fonts[i];
        if (!font->glyphs)
            continue;
        for (int j = 1; j < font->glyph_count; ++j)
            assert(font->glyphs[j - 1].codepoint <= font->glyphs[j].codepoint);
    }
#endif
}

static const Glase_Font *glase_font(const Glase_Renderer *renderer, uint16_t id)
{
    if (id >= renderer->font_count)
        return NULL;
    const Glase_Font *font = &renderer->fonts[id];
    return font->glyphs && font->glyph_count > 0 && font->nominal_size > 0 &&
           font->line_height > 0 ? font : NULL;
}

static uint32_t glase_next_codepoint(const unsigned char **cursor,
                                     const unsigned char *end)
{
    unsigned int first = *(*cursor)++;
    if (first < 0x80)
        return first;

    if (first < 0xc2 || first > 0xf4)
        return GLASE_REPLACEMENT_CODEPOINT;
    int tails = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
    uint32_t value = first & (0x7f >> (tails + 1));
    for (int i = 0; i < tails; ++i) {
        if (*cursor == end)
            return GLASE_REPLACEMENT_CODEPOINT;
        unsigned int byte = **cursor;
        if ((byte & 0xc0) != 0x80)
            return GLASE_REPLACEMENT_CODEPOINT;
        if (i == 0 && ((first == 0xe0 && byte < 0xa0) ||
                       (first == 0xed && byte > 0x9f) ||
                       (first == 0xf0 && byte < 0x90) ||
                       (first == 0xf4 && byte > 0x8f)))
            return GLASE_REPLACEMENT_CODEPOINT;
        ++*cursor;
        value = (value << 6) | (byte & 0x3f);
    }
    return value;
}

static const Glase_Glyph *glase_glyph(const Glase_Font *font, uint32_t codepoint)
{
    int first = 0, last = font->glyph_count;
    while (first < last) {
        int middle = first + (last - first) / 2;
        if (font->glyphs[middle].codepoint < codepoint)
            first = middle + 1;
        else
            last = middle;
    }
    if (first < font->glyph_count && font->glyphs[first].codepoint == codepoint)
        return &font->glyphs[first];
    return NULL;
}

static const Glase_Glyph *glase_text_glyph(const Glase_Font *font, uint32_t codepoint)
{
    const Glase_Glyph *glyph = glase_glyph(font, codepoint);
    return glyph ? glyph : glase_glyph(font, GLASE_REPLACEMENT_CODEPOINT);
}

Clay_Dimensions glase_measure_text(Clay_StringSlice text, Clay_TextElementConfig *config,
                                 void *renderer)
{
    Clay_Dimensions result = {0, 0};
    if (!renderer)
        return result;
    const Glase_Font *font = glase_font((const Glase_Renderer *)renderer, config->fontId);
    if (!font || !config->fontSize)
        return result;

    float scale = config->fontSize / font->nominal_size;
    result.height = font->line_height * scale;
    if (!text.chars || text.length <= 0)
        return result;

    const unsigned char *cursor = (const unsigned char *)text.chars;
    const unsigned char *end = cursor + text.length;
    while (cursor < end) {
        const Glase_Glyph *glyph = glase_text_glyph(font, glase_next_codepoint(&cursor, end));
        if (glyph)
            result.width += glyph->advance * scale;
        /* Clay subtracts one trailing spacing increment from the natural line width. */
        result.width += config->letterSpacing;
    }
    return result;
}

static void glase_draw_text(const Glase_Renderer *renderer, Clay_BoundingBox box,
                            Clay_TextRenderData text)
{
    const Glase_Font *font = glase_font(renderer, text.fontId);
    if (!font || !font->texture || !text.fontSize || !text.stringContents.chars ||
        text.stringContents.length <= 0 || !(text.textColor.a > 0))
        return;

    float scale = text.fontSize / font->nominal_size;
    const unsigned char *cursor = (const unsigned char *)text.stringContents.chars;
    const unsigned char *end = cursor + text.stringContents.length;
    float pen = box.x;
    glBindTexture(GL_TEXTURE_2D, font->texture);
    glUniform1i(renderer->texture_mode_location, GLASE_TEXTURE_GLYPH);
    glUniform4f(renderer->color_location, text.textColor.r / 255.0f,
                text.textColor.g / 255.0f, text.textColor.b / 255.0f,
                text.textColor.a / 255.0f);
    while (cursor < end) {
        const Glase_Glyph *glyph = glase_text_glyph(font, glase_next_codepoint(&cursor, end));
        if (glyph) {
            if (glyph->width > 0 && glyph->height > 0) {
                glUniform4f(renderer->rectangle_location, pen + glyph->offset_x * scale,
                            box.y + glyph->offset_y * scale, glyph->width * scale,
                            glyph->height * scale);
                glUniform4f(renderer->texture_uv_location, glyph->u0, glyph->v0,
                            glyph->u1, glyph->v1);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            }
            pen += glyph->advance * scale;
        }
        pen += text.letterSpacing;
    }
}
