/* 
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
#ifndef RENDERER_H_
#define RENDERER_H_

#include <stdbool.h>

/**
 * Initialize the renderer and create the application window.
 *
 * @param width  Initial window width in pixels.
 * @param height Initial window height in pixels.
 * @param title  Window title.
 *
 * @return true on success, false on failure.
 */
bool renderer_init(int width, int height, const char *title);

/**
 * Check whether the application window has been asked to close.
 *
 * @return true if the window should close, otherwise false.
 */
bool renderer_should_close(void);

/**
 * Process window rendering actions at the beginning of each frame.
 */
void renderer_begin_frame(void);

/**
 * Process window rendering actions at the end of each frame.
 */
void renderer_end_frame(void);

/**
 * Process pending window and input events.
 */
void renderer_poll_events(void);

/**
 * Release renderer resources and terminate the windowing system.
 */
void renderer_shutdown(void);

#endif // RENDERER_H_
