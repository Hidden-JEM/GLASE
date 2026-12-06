/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#ifndef GLASE_GUI_FONT_H
#define GLASE_GUI_FONT_H

#include <glase.h>

enum { WORKBENCH_GLYPH_COUNT = 95 };

bool workbench_load_font(const char *path, Glase_Font *font,
                         Glase_Glyph glyphs[WORKBENCH_GLYPH_COUNT]);

#endif
