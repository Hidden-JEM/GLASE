/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#ifndef GLASE_H_INCLUDED
#define GLASE_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>
#include <clay.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Glyph geometry and advance are measured at the font's nominal size.
 * Offsets are from the pen and the top of the natural line. UVs are the
 * normalized texture coordinates of the glyph's top-left and bottom-right.
 */
typedef struct Glase_Glyph {
    uint32_t codepoint;
    float advance;
    float offset_x, offset_y;
    float width, height;
    float u0, v0, u1, v1;
} Glase_Glyph;

/* Borrowed red-channel coverage atlas and glyphs sorted by code point. */
typedef struct Glase_Font {
    unsigned int texture;
    float nominal_size, line_height;
    const Glase_Glyph *glyphs;
    int glyph_count;
} Glase_Font;

/* Set Clay's imageData to a pointer to one of these descriptors. The host
 * owns the descriptor and its straight-alpha GL_TEXTURE_2D texture. UVs
 * give the top-left and bottom-right of the image in that texture.
 */
typedef struct Glase_Image {
    unsigned int texture;
    float u0, v0, u1, v1;
} Glase_Image;

typedef struct Glase_Renderer {
    unsigned int program;
    unsigned int vertex_array;
    int rectangle_location;
    int layout_size_location;
    int color_location;
    int radii_location;
    int border_widths_location;
    int texture_mode_location;
    int texture_uv_location;
    int texture_sampler_location;
    int rectangle_batch_location;
    int batch_boxes_location;
    int batch_colors_location;
    const Glase_Font *fonts;
    int font_count;
    Glase_Font *system_font;
} Glase_Renderer;

/* Use a zero-initialized renderer and a current OpenGL 3.3 core context
 * with GLAD 2 loaded. Destroy the renderer before destroying its context.
 * On failure, an optional diagnostic buffer receives a terminated string.
 */
bool glase_init(Glase_Renderer *renderer, char *error, int error_capacity);
void glase_destroy(Glase_Renderer *renderer);

/* Register a borrowed font table indexed by Clay fontId. Keep it and its GL
 * textures valid during measurement and drawing. NULL clears the table.
 * Wire the measurement callback with Clay_SetMeasureTextFunction.
 */
void glase_set_fonts(Glase_Renderer *renderer, const Glase_Font *fonts, int count);
Clay_Dimensions glase_measure_text(Clay_StringSlice text, Clay_TextElementConfig *config,
                                 void *renderer);

#ifdef GLASE_ENABLE_SYSTEM_FONTS
/* Select the OS font as fontId 0 and register measurement on the current
 * Clay context. Requires initialized Clay and the renderer's GL context.
 */
bool glase_use_system_font(Glase_Renderer *renderer, char *error, int error_capacity);
#endif

/* Draw Clay fills, borders, text and images with nested scissor commands in order.
 * Other command types are skipped. Use one color draw buffer and viewport.
 * The viewport covers the supplied framebuffer size for this draw.
 */
void glase_draw(const Glase_Renderer *renderer, Clay_RenderCommandArray commands,
                Clay_Dimensions layout_size, int framebuffer_width,
                int framebuffer_height);

#ifdef __cplusplus
}
#endif
#endif /* GLASE_H_INCLUDED */

#if defined(GLASE_IMPLEMENTATION) && !defined(GLASE_IMPLEMENTATION_INCLUDED)
#define GLASE_IMPLEMENTATION_INCLUDED

#include <stdio.h>
#include <stdlib.h>
#if defined(GLASE_ENABLE_SYSTEM_FONTS)
#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#else
#error "GLASE system fonts support Windows and Linux."
#endif
#endif
#include <glad/gl.h>

enum {
    GLASE_TEXTURE_NONE,
    GLASE_TEXTURE_GLYPH,
    GLASE_TEXTURE_IMAGE
};

#define GLASE_RECTANGLE_BATCH_SIZE 64
#define GLASE_STRINGIFY_VALUE(value) #value
#define GLASE_STRINGIFY(value) GLASE_STRINGIFY_VALUE(value)

typedef struct Glase_Rectangle_Batch {
    float boxes[GLASE_RECTANGLE_BATCH_SIZE][4];
    float colors[GLASE_RECTANGLE_BATCH_SIZE][4];
    int count;
} Glase_Rectangle_Batch;

static const char *glase_vertex_source =
    "#version 330 core\n"
    "uniform vec4 rectangle;\n"
    "uniform vec2 layout_size;\n"
    "uniform bool rectangle_batch;\n"
    "uniform vec4 batch_boxes[" GLASE_STRINGIFY(GLASE_RECTANGLE_BATCH_SIZE) "];\n"
    "uniform vec4 batch_colors[" GLASE_STRINGIFY(GLASE_RECTANGLE_BATCH_SIZE) "];\n"
    "out vec2 local_position;\n"
    "flat out vec4 batch_color;\n"
    "const vec2 corners[4] = vec2[4](vec2(0,0), vec2(1,0),"
    "                              vec2(0,1), vec2(1,1));\n"
    "void main() {\n"
    "    vec4 box = rectangle;\n"
    "    if (rectangle_batch) {\n"
    "        box = batch_boxes[gl_InstanceID];\n"
    "        batch_color = batch_colors[gl_InstanceID];\n"
    "    }\n"
    "    local_position = corners[gl_VertexID] * box.zw;\n"
    "    vec2 position = box.xy + local_position;\n"
    "    vec2 clip = position / layout_size * vec2(2,-2) + vec2(-1,1);\n"
    "    gl_Position = vec4(clip, 0, 1);\n"
    "}\n";

#undef GLASE_STRINGIFY
#undef GLASE_STRINGIFY_VALUE

static const char *glase_fragment_source =
    "#version 330 core\n"
    "in vec2 local_position;\n"
    "flat in vec4 batch_color;\n"
    "uniform vec4 rectangle;\n"
    "uniform vec4 color;\n"
    "uniform vec4 radii;\n"
    "uniform vec4 border_widths;\n"
    "uniform int texture_mode;\n"
    "uniform vec4 texture_uv;\n"
    "uniform sampler2D source_texture;\n"
    "uniform bool rectangle_batch;\n"
    "out vec4 fragment_color;\n"
    /* Each corner is a quarter ellipse, measured inward from its box corner. */
    "bool inside_corner(vec2 point, vec2 radius) {\n"
    "    if (any(lessThanEqual(radius, vec2(0))) ||"
    "        any(greaterThanEqual(point, radius))) return true;\n"
    "    vec2 delta = point / radius - vec2(1);\n"
    "    return dot(delta, delta) <= 1.0;\n"
    "}\n"
    "bool inside_shape(vec2 point, vec2 size, vec4 rx, vec4 ry) {\n"
    "    return inside_corner(point, vec2(rx.x, ry.x)) &&\n"
    "           inside_corner(vec2(size.x - point.x, point.y), vec2(rx.y, ry.y)) &&\n"
    "           inside_corner(vec2(point.x, size.y - point.y), vec2(rx.z, ry.z)) &&\n"
    "           inside_corner(size - point, vec2(rx.w, ry.w));\n"
    "}\n"
    "void main() {\n"
    "    if (rectangle_batch) {\n"
    "        fragment_color = batch_color;\n"
    "        return;\n"
    "    }\n"
    "    vec2 size = rectangle.zw;\n"
    "    if (texture_mode == 1) {\n"
    "        vec2 uv = mix(texture_uv.xy, texture_uv.zw, local_position / size);\n"
    "        fragment_color = vec4(color.rgb, color.a * texture(source_texture, uv).r);\n"
    "        return;\n"
    "    }\n"
    "    if (!inside_shape(local_position, size, radii, radii)) discard;\n"
    "    if (any(greaterThan(border_widths, vec4(0)))) {\n"
    /* Move each inside edge inward by its own border width. */
    "        vec2 inner_min = border_widths.xz;\n"
    "        vec2 inner_size = size - inner_min - border_widths.yw;\n"
    "        vec2 point = local_position - inner_min;\n"
    "        vec4 rx = radii - border_widths.xyxy;\n"
    "        vec4 ry = radii - border_widths.zzww;\n"
    "        if (all(greaterThanEqual(point, vec2(0))) &&\n"
    "            all(lessThan(point, inner_size)) &&\n"
    "            inside_shape(point, inner_size, rx, ry)) discard;\n"
    "    }\n"
    "    fragment_color = color;\n"
    "    if (texture_mode == 2) {\n"
    "        vec2 uv = mix(texture_uv.xy, texture_uv.zw, local_position / size);\n"
    "        fragment_color *= texture(source_texture, uv);\n"
    "    }\n"
    "}\n";

static bool glase_error(char *error, int capacity, const char *message)
{
    if (error && capacity > 0)
        snprintf(error, (size_t)capacity, "%s", message);
    return false;
}

static GLuint glase_compile(GLenum type, const char *source,
                            char *error, int capacity)
{
    GLuint shader = glCreateShader(type);
    if (!shader) {
        glase_error(error, capacity, "Could not create GLASE shader.");
        return 0;
    }

    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint compiled;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;

    glase_error(error, capacity, "Could not compile GLASE shader.");
    if (error && capacity > 1)
        glGetShaderInfoLog(shader, capacity, NULL, error);
    glDeleteShader(shader);
    return 0;
}

bool glase_init(Glase_Renderer *renderer, char *error, int error_capacity)
{
    if (!GLAD_GL_VERSION_3_3)
        return glase_error(error, error_capacity, "Load OpenGL 3.3 with GLAD first.");

    GLuint vertex = glase_compile(GL_VERTEX_SHADER, glase_vertex_source,
                                  error, error_capacity);
    if (!vertex)
        return false;

    GLuint fragment = glase_compile(GL_FRAGMENT_SHADER, glase_fragment_source,
                                    error, error_capacity);
    if (!fragment) {
        glDeleteShader(vertex);
        return false;
    }

    GLuint program = glCreateProgram();
    if (program) {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDetachShader(program, vertex);
        glDetachShader(program, fragment);
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!program)
        return glase_error(error, error_capacity, "Could not create GLASE program.");

    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        glase_error(error, error_capacity, "Could not link GLASE program.");
        if (error && error_capacity > 1)
            glGetProgramInfoLog(program, error_capacity, NULL, error);
        glDeleteProgram(program);
        return false;
    }

    GLuint vertex_array = 0;
    glGenVertexArrays(1, &vertex_array);
    if (!vertex_array) {
        glDeleteProgram(program);
        return glase_error(error, error_capacity, "Could not create GLASE vertex array.");
    }

    renderer->program = program;
    renderer->vertex_array = vertex_array;
    renderer->rectangle_location = glGetUniformLocation(program, "rectangle");
    renderer->layout_size_location = glGetUniformLocation(program, "layout_size");
    renderer->color_location = glGetUniformLocation(program, "color");
    renderer->radii_location = glGetUniformLocation(program, "radii");
    renderer->border_widths_location = glGetUniformLocation(program, "border_widths");
    renderer->texture_mode_location = glGetUniformLocation(program, "texture_mode");
    renderer->texture_uv_location = glGetUniformLocation(program, "texture_uv");
    renderer->texture_sampler_location = glGetUniformLocation(program, "source_texture");
    renderer->rectangle_batch_location = glGetUniformLocation(program, "rectangle_batch");
    renderer->batch_boxes_location = glGetUniformLocation(program, "batch_boxes[0]");
    renderer->batch_colors_location = glGetUniformLocation(program, "batch_colors[0]");
    return true;
}

void glase_destroy(Glase_Renderer *renderer)
{
    if (renderer->system_font) {
        glDeleteTextures(1, &renderer->system_font->texture);
        free(renderer->system_font);
        renderer->system_font = NULL;
    }
    if (renderer->vertex_array)
        glDeleteVertexArrays(1, &renderer->vertex_array);
    if (renderer->program)
        glDeleteProgram(renderer->program);
    renderer->vertex_array = 0;
    renderer->program = 0;
    glase_set_fonts(renderer, NULL, 0);
}

void glase_set_fonts(Glase_Renderer *renderer, const Glase_Font *fonts, int count)
{
    renderer->fonts = fonts;
    renderer->font_count = fonts && count > 0 ? count : 0;
}

#ifdef GLASE_ENABLE_SYSTEM_FONTS
enum {
    GLASE_SYSTEM_FONT_SIZE = 32,
    GLASE_SYSTEM_GLYPH_COUNT = 192,
    GLASE_SYSTEM_CELL = 64,
    GLASE_SYSTEM_COLUMNS = 16,
    GLASE_SYSTEM_ATLAS_WIDTH = GLASE_SYSTEM_CELL * GLASE_SYSTEM_COLUMNS,
    GLASE_SYSTEM_ATLAS_HEIGHT = GLASE_SYSTEM_CELL * 12
};

typedef struct Glase_System_Font {
    Glase_Font font;
    Glase_Glyph glyphs[GLASE_SYSTEM_GLYPH_COUNT];
} Glase_System_Font;

#ifdef _WIN32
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
    unsigned char bitmap[GLASE_SYSTEM_CELL * GLASE_SYSTEM_CELL];
    DWORD bytes = GetGlyphOutlineW(source->dc, index, GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX,
                                   &metrics, sizeof(bitmap), bitmap, &transform);
    if (bytes == GDI_ERROR || metrics.gmBlackBoxX > GLASE_SYSTEM_CELL - 2 ||
        metrics.gmBlackBoxY > GLASE_SYSTEM_CELL - 2)
        return false;

    glyph->advance = (float)metrics.gmCellIncX;
    glyph->offset_x = (float)metrics.gmptGlyphOrigin.x;
    glyph->offset_y = source->ascent - (float)metrics.gmptGlyphOrigin.y;
    glyph->width = (float)metrics.gmBlackBoxX;
    glyph->height = (float)metrics.gmBlackBoxY;
    unsigned int row_bytes = (metrics.gmBlackBoxX + 3u) & ~3u;
    if (bytes && bytes < row_bytes * metrics.gmBlackBoxY)
        return false;
    for (unsigned int y = 0; bytes && y < metrics.gmBlackBoxY; ++y)
        for (unsigned int x = 0; x < metrics.gmBlackBoxX; ++x)
            pixels[y * stride + x] = (unsigned char)(bitmap[y * row_bytes + x] * 255u / 64u);
    return true;
}
#else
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
    if (bitmap->width > GLASE_SYSTEM_CELL - 2 || bitmap->rows > GLASE_SYSTEM_CELL - 2 ||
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
#endif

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

typedef struct Glase_Clip {
    int left, top, right, bottom;
} Glase_Clip;

static int glase_clip_edge(double position, float layout_extent, int pixel_extent)
{
    double pixels = position / layout_extent * pixel_extent;
    if (!(pixels > 0))
        return 0;
    if (pixels >= pixel_extent)
        return pixel_extent;
    return (int)(pixels + 0.5);
}

static void glase_apply_clip(const Glase_Clip *clip, int framebuffer_height)
{
    glScissor(clip->left, framebuffer_height - clip->bottom,
              clip->right - clip->left, clip->bottom - clip->top);
}

static float glase_nonnegative(float value)
{
    return value > 0.0f ? value : 0.0f;
}

static float glase_radius_scale(float extent, float radii_sum, float current)
{
    float limit = radii_sum > extent ? extent / radii_sum : 1.0f;
    return limit < current ? limit : current;
}

static void glase_flush_rectangles(const Glase_Renderer *renderer,
                                   Glase_Rectangle_Batch *batch)
{
    if (!batch->count)
        return;

    glUniform1i(renderer->rectangle_batch_location, GL_TRUE);
    glUniform4fv(renderer->batch_boxes_location, batch->count, batch->boxes[0]);
    glUniform4fv(renderer->batch_colors_location, batch->count, batch->colors[0]);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, batch->count);
    glUniform1i(renderer->rectangle_batch_location, GL_FALSE);
    batch->count = 0;
}

static void glase_batch_rectangle(const Glase_Renderer *renderer, Glase_Rectangle_Batch *batch,
                                  Clay_BoundingBox box, Clay_Color color)
{
    if (!(box.width > 0 && box.height > 0 && color.a > 0))
        return;
    if (batch->count == GLASE_RECTANGLE_BATCH_SIZE)
        glase_flush_rectangles(renderer, batch);

    float *bounds = batch->boxes[batch->count];
    float *rgba = batch->colors[batch->count++];
    bounds[0] = box.x;
    bounds[1] = box.y;
    bounds[2] = box.width;
    bounds[3] = box.height;
    rgba[0] = color.r / 255.0f;
    rgba[1] = color.g / 255.0f;
    rgba[2] = color.b / 255.0f;
    rgba[3] = color.a / 255.0f;
}

static void glase_draw_shape(const Glase_Renderer *renderer, Clay_BoundingBox box,
                             Clay_Color color, Clay_CornerRadius radii,
                             Clay_BorderWidth widths, int texture_mode)
{
    if (!(box.width > 0 && box.height > 0 && color.a > 0))
        return;

    float tl = glase_nonnegative(radii.topLeft);
    float tr = glase_nonnegative(radii.topRight);
    float bl = glase_nonnegative(radii.bottomLeft);
    float br = glase_nonnegative(radii.bottomRight);
    /* Keep all corners proportional when adjacent radii exceed an edge. */
    float scale = glase_radius_scale(box.width, tl + tr, 1.0f);
    scale = glase_radius_scale(box.width, bl + br, scale);
    scale = glase_radius_scale(box.height, tl + bl, scale);
    scale = glase_radius_scale(box.height, tr + br, scale);

    glUniform4f(renderer->rectangle_location, box.x, box.y, box.width, box.height);
    glUniform4f(renderer->color_location, color.r / 255.0f, color.g / 255.0f,
                color.b / 255.0f, color.a / 255.0f);
    glUniform4f(renderer->radii_location, tl * scale, tr * scale, bl * scale, br * scale);
    glUniform4f(renderer->border_widths_location, widths.left, widths.right,
                widths.top, widths.bottom);
    glUniform1i(renderer->texture_mode_location, texture_mode);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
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

static void glase_draw_image(const Glase_Renderer *renderer, Clay_BoundingBox box,
                             Clay_ImageRenderData image)
{
    const Glase_Image *source = (const Glase_Image *)image.imageData;
    if (!source || !source->texture)
        return;

    Clay_Color tint = image.backgroundColor;
    if (tint.r == 0 && tint.g == 0 && tint.b == 0 && tint.a == 0) {
        Clay_Color untinted = {255, 255, 255, 255};
        tint = untinted;
    }

    Clay_BorderWidth no_border = {0, 0, 0, 0, 0};
    glBindTexture(GL_TEXTURE_2D, source->texture);
    glUniform4f(renderer->texture_uv_location, source->u0, source->v0,
                source->u1, source->v1);
    glase_draw_shape(renderer, box, tint, image.cornerRadius, no_border,
                     GLASE_TEXTURE_IMAGE);
}

void glase_draw(const Glase_Renderer *renderer, Clay_RenderCommandArray commands,
                Clay_Dimensions layout_size, int framebuffer_width,
                int framebuffer_height)
{
    if (!renderer->program || commands.length <= 0 ||
        framebuffer_width <= 0 || framebuffer_height <= 0 ||
        !(layout_size.width > 0 && layout_size.height > 0))
        return;

    /* Most UIs use shallow nesting. Reserve deeper stacks before touching GL. */
    Glase_Clip local_clips[16];
    Glase_Clip *clips = local_clips;
    size_t depth = 0, max_depth = 0;
    bool uses_textures = false;
    for (int i = 0; i < commands.length; ++i) {
        Clay_RenderCommandType type = commands.internalArray[i].commandType;
        if (type == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START) {
            ++depth;
            if (depth > max_depth)
                max_depth = depth;
        } else if (type == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END && depth) {
            --depth;
        } else if (type == CLAY_RENDER_COMMAND_TYPE_IMAGE ||
                   (type == CLAY_RENDER_COMMAND_TYPE_TEXT && renderer->font_count)) {
            uses_textures = true;
        }
    }
    if (max_depth >= sizeof(local_clips) / sizeof(local_clips[0])) {
        if (max_depth >= SIZE_MAX / sizeof(*clips))
            return;
        clips = (Glase_Clip *)malloc((max_depth + 1) * sizeof(*clips));
        if (!clips)
            return;
    }
    depth = 0;
    Glase_Clip full_clip = {0, 0, framebuffer_width, framebuffer_height};
    clips[0] = full_clip;

    GLint program, vertex_array, viewport[4], polygon_mode[2];
    GLint scissor_box[4];
    GLint src_rgb, dst_rgb, src_alpha, dst_alpha, equation_rgb, equation_alpha;
    GLboolean color_mask[4];
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertex_array);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_POLYGON_MODE, polygon_mode);
    glGetIntegerv(GL_SCISSOR_BOX, scissor_box);
    glGetBooleani_v(GL_COLOR_WRITEMASK, 0, color_mask);
    glGetIntegerv(GL_BLEND_SRC_RGB, &src_rgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst_rgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &src_alpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dst_alpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &equation_rgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equation_alpha);

    const GLenum tests[] = {
        GL_DEPTH_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_CULL_FACE,
        GL_RASTERIZER_DISCARD, GL_COLOR_LOGIC_OP, GL_SAMPLE_ALPHA_TO_COVERAGE,
        GL_SAMPLE_COVERAGE, GL_SAMPLE_MASK
    };
    GLboolean enabled[sizeof(tests) / sizeof(tests[0])];
    for (unsigned int i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        enabled[i] = glIsEnabled(tests[i]);
        glDisable(tests[i]);
    }

    GLboolean blend = glIsEnabledi(GL_BLEND, 0);
    glEnablei(GL_BLEND, 0);
    /* GLAD generated for 3.3 may omit indexed blend functions. The
     * baseline contract uses a single draw buffer and global blend factors.
     */
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
                        GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glViewport(0, 0, framebuffer_width, framebuffer_height);
    glUseProgram(renderer->program);
    glBindVertexArray(renderer->vertex_array);
    glUniform2f(renderer->layout_size_location, layout_size.width, layout_size.height);
    GLint active_texture = GL_TEXTURE0, texture = 0, sampler = 0;
    if (uses_textures) {
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active_texture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
        glBindSampler(0, 0);
        glUniform1i(renderer->texture_sampler_location, 0);
    }

    Glase_Rectangle_Batch batch;
    batch.count = 0;
    for (int i = 0; i < commands.length; ++i) {
        const Clay_RenderCommand *command = &commands.internalArray[i];
        Clay_BoundingBox box = command->boundingBox;
        if (command->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE) {
            Clay_RectangleRenderData rectangle = command->renderData.rectangle;
            Clay_CornerRadius radii = rectangle.cornerRadius;
            if (!(radii.topLeft > 0 || radii.topRight > 0 ||
                  radii.bottomLeft > 0 || radii.bottomRight > 0)) {
                glase_batch_rectangle(renderer, &batch, box, rectangle.backgroundColor);
                continue;
            }
        }
        /* Flush before changing scissor state or drawing a different command. */
        glase_flush_rectangles(renderer, &batch);
        if (command->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START) {
            Glase_Clip clip = clips[depth];
            bool horizontal = command->renderData.clip.horizontal;
            bool vertical = command->renderData.clip.vertical;
            /* Clay's floating-root scissors carry bounds and omit axis flags. */
            if (horizontal || !vertical) {
                int left = glase_clip_edge(box.x, layout_size.width, framebuffer_width);
                int right = glase_clip_edge((double)box.x + box.width,
                                            layout_size.width, framebuffer_width);
                if (left > clip.left)
                    clip.left = left;
                if (right < clip.right)
                    clip.right = right;
                if (clip.right < clip.left)
                    clip.right = clip.left;
            }
            if (vertical || !horizontal) {
                int top = glase_clip_edge(box.y, layout_size.height, framebuffer_height);
                int bottom = glase_clip_edge((double)box.y + box.height,
                                             layout_size.height, framebuffer_height);
                if (top > clip.top)
                    clip.top = top;
                if (bottom < clip.bottom)
                    clip.bottom = bottom;
                if (clip.bottom < clip.top)
                    clip.bottom = clip.top;
            }
            clips[++depth] = clip;
            glEnable(GL_SCISSOR_TEST);
            glase_apply_clip(&clip, framebuffer_height);
            continue;
        }
        if (command->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END) {
            if (depth && --depth)
                glase_apply_clip(&clips[depth], framebuffer_height);
            else
                glDisable(GL_SCISSOR_TEST);
            continue;
        }
        if (command->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE) {
            Clay_RectangleRenderData rectangle = command->renderData.rectangle;
            Clay_BorderWidth no_border = {0, 0, 0, 0, 0};
            glase_draw_shape(renderer, box, rectangle.backgroundColor,
                             rectangle.cornerRadius, no_border, GLASE_TEXTURE_NONE);
        } else if (command->commandType == CLAY_RENDER_COMMAND_TYPE_BORDER) {
            Clay_BorderRenderData border = command->renderData.border;
            if (border.width.left || border.width.right ||
                border.width.top || border.width.bottom)
                glase_draw_shape(renderer, box, border.color, border.cornerRadius, border.width,
                                 GLASE_TEXTURE_NONE);
        } else if (command->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
            glase_draw_text(renderer, box, command->renderData.text);
        } else if (command->commandType == CLAY_RENDER_COMMAND_TYPE_IMAGE) {
            glase_draw_image(renderer, box, command->renderData.image);
        }
    }
    glase_flush_rectangles(renderer, &batch);

    if (uses_textures) {
        glBindTexture(GL_TEXTURE_2D, (GLuint)texture);
        glBindSampler(0, (GLuint)sampler);
        glActiveTexture((GLenum)active_texture);
    }
    glBindVertexArray((GLuint)vertex_array);
    glUseProgram((GLuint)program);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glDisable(GL_SCISSOR_TEST);
    glScissor(scissor_box[0], scissor_box[1], scissor_box[2], scissor_box[3]);
    glPolygonMode(GL_FRONT_AND_BACK, (GLenum)polygon_mode[0]);
    glColorMaski(0, color_mask[0], color_mask[1], color_mask[2], color_mask[3]);
    glBlendFuncSeparate((GLenum)src_rgb, (GLenum)dst_rgb,
                        (GLenum)src_alpha, (GLenum)dst_alpha);
    glBlendEquationSeparate((GLenum)equation_rgb, (GLenum)equation_alpha);
    if (!blend)
        glDisablei(GL_BLEND, 0);
    for (unsigned int i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        if (enabled[i])
            glEnable(tests[i]);
    }
    if (clips != local_clips)
        free(clips);
}
#undef GLASE_RECTANGLE_BATCH_SIZE
#endif /* GLASE_IMPLEMENTATION */
