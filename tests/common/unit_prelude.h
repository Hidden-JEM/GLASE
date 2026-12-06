/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Each unit test is one translation unit that compiles GLAD, Clay and GLASE
 * itself, so it can reach GLASE's static helpers and swap GLAD's function
 * pointers for the fake in fake_gl.h.
 */
#ifndef GLASE_TEST_UNIT_PRELUDE_H
#define GLASE_TEST_UNIT_PRELUDE_H

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#undef GLAD_GL_IMPLEMENTATION

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

#include "check.h"
#include "fake_gl.h"

/* A tiny font for measurement and text tests. Advances are distinct powers
 * of two so a total width shows exactly which glyphs were counted.
 *   'A' advance 1   'B' advance 2   U+00E9 advance 4   U+20AC advance 8
 *   U+1F600 advance 16   U+FFFD advance 32   ' ' advance 64 (no drawable area)
 */
static const Glase_Glyph test_glyphs[] = {
    {' ', 64, 0, 0, 0, 0, 0, 0, 0, 0},
    {'A', 1, 0.5f, 2, 3, 4, 0.0f, 0.0f, 0.25f, 0.5f},
    {'B', 2, 0, 1, 2, 3, 0.25f, 0.0f, 0.5f, 0.5f},
    {0xe9, 4, 0, 0, 1, 1, 0, 0, 0, 0},
    {0x20ac, 8, 0, 0, 1, 1, 0, 0, 0, 0},
    {0xfffd, 32, 0, 0, 1, 1, 0, 0, 0, 0},
    {0x1f600, 16, 0, 0, 1, 1, 0, 0, 0, 0},
};
/* Same glyphs without U+FFFD. */
static const Glase_Glyph test_glyphs_no_replacement[] = {
    {' ', 64, 0, 0, 0, 0, 0, 0, 0, 0},
    {'A', 1, 0, 0, 1, 1, 0, 0, 0, 0},
    {'B', 2, 0, 0, 1, 1, 0, 0, 0, 0},
};

#define TEST_COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

static inline Glase_Font test_font(void)
{
    Glase_Font font = {42, 10.0f, 12.0f, test_glyphs, TEST_COUNT(test_glyphs)};
    return font;
}

static inline Clay_StringSlice test_slice(const char *chars, int length)
{
    Clay_StringSlice slice;
    slice.length = length;
    slice.chars = chars;
    slice.baseChars = chars;
    return slice;
}

static inline Clay_StringSlice test_cstr(const char *chars)
{
    return test_slice(chars, (int)strlen(chars));
}

static inline Clay_TextElementConfig test_text_config(uint16_t font_id, uint16_t size, uint16_t spacing)
{
    Clay_TextElementConfig config;
    memset(&config, 0, sizeof(config));
    config.fontId = font_id;
    config.fontSize = size;
    config.letterSpacing = spacing;
    return config;
}

static inline Clay_RenderCommandArray test_commands(Clay_RenderCommand *commands, int length)
{
    Clay_RenderCommandArray array;
    array.capacity = length;
    array.length = length;
    array.internalArray = commands;
    return array;
}

static inline Clay_RenderCommand test_rect(float x, float y, float w, float h,
                                    float r, float g, float b, float a)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE;
    command.boundingBox.x = x;
    command.boundingBox.y = y;
    command.boundingBox.width = w;
    command.boundingBox.height = h;
    command.renderData.rectangle.backgroundColor.r = r;
    command.renderData.rectangle.backgroundColor.g = g;
    command.renderData.rectangle.backgroundColor.b = b;
    command.renderData.rectangle.backgroundColor.a = a;
    return command;
}

static inline Clay_RenderCommand test_scissor(float x, float y, float w, float h,
                                       bool horizontal, bool vertical)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_START;
    command.boundingBox.x = x;
    command.boundingBox.y = y;
    command.boundingBox.width = w;
    command.boundingBox.height = h;
    command.renderData.clip.horizontal = horizontal;
    command.renderData.clip.vertical = vertical;
    return command;
}

static inline Clay_RenderCommand test_scissor_end(void)
{
    Clay_RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.commandType = CLAY_RENDER_COMMAND_TYPE_SCISSOR_END;
    return command;
}

static inline Clay_Dimensions test_size(float w, float h)
{
    Clay_Dimensions size;
    size.width = w;
    size.height = h;
    return size;
}

#endif
