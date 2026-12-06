/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

enum {
    GLASE_SYSTEM_FONT_SIZE = 32,
    GLASE_SYSTEM_GLYPH_COUNT = 192,
    GLASE_SYSTEM_CELL = 64,
    GLASE_SYSTEM_COLUMNS = 16,
    GLASE_SYSTEM_ATLAS_WIDTH = GLASE_SYSTEM_CELL * GLASE_SYSTEM_COLUMNS,
    GLASE_SYSTEM_ATLAS_HEIGHT = GLASE_SYSTEM_CELL * 12
};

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
        glyph.codepoint = i < 95 ? (uint32_t)(32 + i) :
                          i < 191 ? (uint32_t)(160 + i - 95) : 0xfffdu;
        int x = (i % GLASE_SYSTEM_COLUMNS) * GLASE_SYSTEM_CELL + 1;
        int y = (i / GLASE_SYSTEM_COLUMNS) * GLASE_SYSTEM_CELL + 1;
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

    if (!count || system->glyphs[count - 1].codepoint != 0xfffd) {
        for (int i = 0; i < count; ++i) {
            if (system->glyphs[i].codepoint == '?') {
                system->glyphs[count] = system->glyphs[i];
                system->glyphs[count++].codepoint = 0xfffd;
                break;
            }
        }
    }
    if (!count || system->glyphs[count - 1].codepoint != 0xfffd || !(line_height > 0)) {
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
