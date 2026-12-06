/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

void glase_set_fonts(Glase_Renderer *renderer, const Glase_Font *fonts, int count)
{
    renderer->fonts = fonts;
    renderer->font_count = fonts && count > 0 ? count : 0;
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
        return 0xfffd;
    int tails = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
    uint32_t value = first & (0x7f >> (tails + 1));
    if (end - *cursor < tails)
        return 0xfffd;
    for (int i = 0; i < tails; ++i) {
        unsigned int byte = (*cursor)[i];
        if ((byte & 0xc0) != 0x80)
            return 0xfffd;
        value = (value << 6) | (byte & 0x3f);
    }
    if ((tails == 2 && value < 0x800) || (tails == 3 && value < 0x10000) ||
        (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
        return 0xfffd;

    *cursor += tails;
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
    return glyph ? glyph : glase_glyph(font, 0xfffd);
}

Clay_Dimensions glase_measure_text(Clay_StringSlice text, Clay_TextElementConfig *config,
                                 void *renderer)
{
    Clay_Dimensions result = {0, 0};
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
        if (cursor < end)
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
