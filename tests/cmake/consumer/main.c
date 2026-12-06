/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
/* Application code: includes only the public header and links against the
 * implementation in glase_impl.c. Runs without an OpenGL context.
 */
#include <stdio.h>
#include <string.h>

#include <glase.h>

int main(void)
{
    Glase_Renderer renderer;
    memset(&renderer, 0, sizeof renderer);

    Clay_TextElementConfig config;
    memset(&config, 0, sizeof config);
    config.fontSize = 16;
    Clay_StringSlice text = {5, "Hello", "Hello"};

    /* A NULL renderer measures as zero; an empty font table measures as zero. */
    Clay_Dimensions size = glase_measure_text(text, &config, NULL);
    if (size.width != 0 || size.height != 0) {
        fprintf(stderr, "measure with NULL renderer returned %gx%g\n",
                (double)size.width, (double)size.height);
        return 1;
    }
    glase_set_fonts(&renderer, NULL, 0);
    size = glase_measure_text(text, &config, &renderer);
    if (size.width != 0 || size.height != 0) {
        fprintf(stderr, "measure without fonts returned %gx%g\n",
                (double)size.width, (double)size.height);
        return 1;
    }

    /* An uninitialized renderer draws nothing and touches no OpenGL state. */
    Clay_RenderCommandArray commands;
    memset(&commands, 0, sizeof commands);
    Clay_Dimensions layout = {100, 100};
    glase_draw(&renderer, commands, layout, 100, 100);

#ifdef GLASE_ENABLE_SYSTEM_FONTS
    /* Without Clay or GL initialized the helper reports an error, which
     * proves the platform font backend compiled and linked.
     */
    char error[128] = {0};
    if (glase_use_system_font(&renderer, error, (int)sizeof error) || !error[0]) {
        fprintf(stderr, "glase_use_system_font should fail before initialization\n");
        return 1;
    }
    printf("system font: %s\n", error);
#endif
    printf("GLASE consumer OK\n");
    return 0;
}
