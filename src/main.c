/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#define CLAY_IMPLEMENTATION
#include <clay/v0.14/clay.h>

#include <renderer.h>

int main(void)
{
    if (!renderer_init(1280, 720, "GUI"))
    {
        return 1;
    }

    /* Clay experiments will go here. */
    while (!renderer_should_close())
    {
        renderer_poll_events();

        renderer_begin_frame();

        /*
         * Eventually:
         *
         * Clay layout
         * Renderer commands
         * OpenGL drawing
         */

        renderer_end_frame();
    }

    renderer_shutdown();

    return 0;
}
