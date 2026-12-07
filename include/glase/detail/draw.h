/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* Private GLASE implementation header: glase_draw, rectangle batching,
 * clipping, and saving and restoring the host's OpenGL state.
 *
 * Included last by glase.h. Uses GLASE_RECTANGLE_BATCH_SIZE and
 * GLASE_TEXTURE_* (renderer.h), glase_draw_text (text.h), malloc and free
 * (<stdlib.h>), and GLAD.
 */
#ifndef GLASE_IMPLEMENTATION_INCLUDED
#error "glase/detail/draw.h is private. Include glase.h with GLASE_IMPLEMENTATION defined."
#endif
#ifndef GLASE_DETAIL_TEXT_H
#error "glase/detail/draw.h requires glase/detail/renderer.h and text.h. Include glase.h instead."
#endif

typedef struct Glase_Rectangle_Batch {
    float boxes[GLASE_RECTANGLE_BATCH_SIZE][4];
    float colors[GLASE_RECTANGLE_BATCH_SIZE][4];
    int count;
} Glase_Rectangle_Batch;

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

static const GLenum glase_draw_tests[] = {
    GL_DEPTH_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_CULL_FACE,
    GL_RASTERIZER_DISCARD, GL_COLOR_LOGIC_OP, GL_SAMPLE_ALPHA_TO_COVERAGE,
    GL_SAMPLE_COVERAGE, GL_SAMPLE_MASK
};

typedef struct Glase_Draw_State {
    GLint program, vertex_array, viewport[4], polygon_mode[2];
    GLint scissor_box[4];
    GLint src_rgb, dst_rgb, src_alpha, dst_alpha, equation_rgb, equation_alpha;
    GLboolean color_mask[4];
    GLboolean enabled[sizeof(glase_draw_tests) / sizeof(glase_draw_tests[0])];
    GLboolean blend;
    GLint active_texture, texture, sampler;
} Glase_Draw_State;

static void glase_begin_draw(Glase_Draw_State *state, const Glase_Renderer *renderer,
                             Clay_Dimensions layout_size, int framebuffer_width,
                             int framebuffer_height, bool uses_textures)
{
    glGetIntegerv(GL_CURRENT_PROGRAM, &state->program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &state->vertex_array);
    glGetIntegerv(GL_VIEWPORT, state->viewport);
    glGetIntegerv(GL_POLYGON_MODE, state->polygon_mode);
    glGetIntegerv(GL_SCISSOR_BOX, state->scissor_box);
    glGetBooleani_v(GL_COLOR_WRITEMASK, 0, state->color_mask);
    glGetIntegerv(GL_BLEND_SRC_RGB, &state->src_rgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &state->dst_rgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &state->src_alpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &state->dst_alpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &state->equation_rgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &state->equation_alpha);

    for (unsigned int i = 0; i < sizeof(glase_draw_tests) / sizeof(glase_draw_tests[0]); ++i) {
        state->enabled[i] = glIsEnabled(glase_draw_tests[i]);
        glDisable(glase_draw_tests[i]);
    }

    state->blend = glIsEnabledi(GL_BLEND, 0);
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
    if (uses_textures) {
        glGetIntegerv(GL_ACTIVE_TEXTURE, &state->active_texture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &state->texture);
        glGetIntegerv(GL_SAMPLER_BINDING, &state->sampler);
        glBindSampler(0, 0);
        glUniform1i(renderer->texture_sampler_location, 0);
    }
}

static void glase_end_draw(const Glase_Draw_State *state, bool uses_textures)
{
    if (uses_textures) {
        glBindTexture(GL_TEXTURE_2D, (GLuint)state->texture);
        glBindSampler(0, (GLuint)state->sampler);
        glActiveTexture((GLenum)state->active_texture);
    }
    glBindVertexArray((GLuint)state->vertex_array);
    glUseProgram((GLuint)state->program);
    glViewport(state->viewport[0], state->viewport[1], state->viewport[2], state->viewport[3]);
    glDisable(GL_SCISSOR_TEST);
    glScissor(state->scissor_box[0], state->scissor_box[1], state->scissor_box[2], state->scissor_box[3]);
    glPolygonMode(GL_FRONT_AND_BACK, (GLenum)state->polygon_mode[0]);
    glColorMaski(0, state->color_mask[0], state->color_mask[1], state->color_mask[2], state->color_mask[3]);
    glBlendFuncSeparate((GLenum)state->src_rgb, (GLenum)state->dst_rgb,
                        (GLenum)state->src_alpha, (GLenum)state->dst_alpha);
    glBlendEquationSeparate((GLenum)state->equation_rgb, (GLenum)state->equation_alpha);
    if (!state->blend)
        glDisablei(GL_BLEND, 0);
    for (unsigned int i = 0; i < sizeof(glase_draw_tests) / sizeof(glase_draw_tests[0]); ++i) {
        if (state->enabled[i])
            glEnable(glase_draw_tests[i]);
    }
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

    Glase_Draw_State state;
    glase_begin_draw(&state, renderer, layout_size, framebuffer_width,
                     framebuffer_height, uses_textures);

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

    glase_end_draw(&state, uses_textures);
    if (clips != local_clips)
        free(clips);
}
