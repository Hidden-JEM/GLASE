/*
 * Copyright (c) 2026 Hidden-JEM
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#ifndef GLASE_H_INCLUDED
#define GLASE_H_INCLUDED

/* GLASE release version. These match the CMake project version. */
#define GLASE_VERSION_MAJOR 0
#define GLASE_VERSION_MINOR 1
#define GLASE_VERSION_PATCH 0
#define GLASE_VERSION_STRING "0.1.0"
/* One integer for comparisons: major * 10000 + minor * 100 + patch. */
#define GLASE_VERSION \
    (GLASE_VERSION_MAJOR * 10000 + GLASE_VERSION_MINOR * 100 + GLASE_VERSION_PATCH)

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
 * Reinitializing a live renderer fails and leaves it intact.
 * On failure, an optional diagnostic buffer receives a terminated string.
 */
bool glase_init(Glase_Renderer *renderer, char *error, int error_capacity);
void glase_destroy(Glase_Renderer *renderer);

/* Register a borrowed font table indexed by Clay fontId. Keep it and its GL
 * textures valid during measurement and drawing. Supply accurate array counts
 * and sort each glyph array by code point. NULL clears the table.
 */
void glase_set_fonts(Glase_Renderer *renderer, const Glase_Font *fonts, int count);
/* Register with Clay_SetMeasureTextFunction. Nonempty runs include trailing
 * letter spacing. A NULL renderer returns zero dimensions.
 */
Clay_Dimensions glase_measure_text(Clay_StringSlice text, Clay_TextElementConfig *config,
                                 void *renderer);

#ifdef GLASE_ENABLE_SYSTEM_FONTS
/* Select the OS font as fontId 0 and register measurement on the current
 * Clay context. Requires initialized Clay and the renderer's GL context.
 * A failed atlas upload can leave an OpenGL error for the host to inspect.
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

#include <glad/gl.h>

/* Private implementation headers, in dependency order. Each one checks that
 * it is included from here and after the headers it uses:
 *   renderer.h     shaders, glase_init/destroy, glase_error, GLASE_TEXTURE_*
 *   text.h         fonts, UTF-8, measurement, glyph drawing (uses renderer.h)
 *   system_font.h  optional system font atlas and its platform backends
 *                  (uses renderer.h and text.h)
 *   draw.h         glase_draw, batching, clipping, GL state (uses all above)
 */
#include "glase/detail/renderer.h"
#include "glase/detail/text.h"
#ifdef GLASE_ENABLE_SYSTEM_FONTS
#include "glase/detail/system_font.h"
#endif
#include "glase/detail/draw.h"

#undef GLASE_RECTANGLE_BATCH_SIZE
#endif /* GLASE_IMPLEMENTATION */
