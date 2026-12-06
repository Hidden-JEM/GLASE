/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */

/* glase_use_system_font (API.md, "Text with the system font"):
 *  - requires initialized GLASE and a current Clay context
 *  - selects the OS UI face as font ID 0 and registers Clay's measure callback
 *  - returns false on failure and leaves the previous font registration
 *  - covers printable ASCII and Latin-1 with a replacement glyph
 *  - reuses the atlas until glase_destroy
 *  - a failed atlas upload keeps the previous fonts and any host GL error
 * Runs on Linux (Fontconfig and FreeType) and Windows (GDI). The
 * missing-font case is Linux only: it points Fontconfig at an empty
 * configuration. Every other case, including the forced atlas upload
 * failure, runs on both.
 */
#define GLASE_ENABLE_SYSTEM_FONTS
#include "../common/render_prelude.h"

#ifdef __linux__
#include <unistd.h>
#endif

static Glase_Renderer renderer;
static void *clay_memory;

static const Glase_Glyph custom_glyph[] = {{'A', 7, 0, 0, 1, 1, 0, 0, 1, 1}};
static Glase_Font custom_font = {1, 10, 10, custom_glyph, 1};

static void start_clay(void)
{
    uint32_t capacity = Clay_MinMemorySize();
    clay_memory = malloc(capacity);
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, clay_memory),
                    render_size(400, 100), (Clay_ErrorHandler){0});
}

static void stop_clay(void)
{
    Clay_SetCurrentContext(NULL);
    free(clay_memory);
    clay_memory = NULL;
}

static float clay_text_width(const char *chars, int length)
{
    Clay_String string = {false, length, chars};
    Clay_BeginLayout();
    CLAY({.id = CLAY_ID("root")}) {
        CLAY_TEXT(string, CLAY_TEXT_CONFIG({.fontSize = 32}));
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    for (int i = 0; i < commands.length; ++i)
        if (commands.internalArray[i].commandType == CLAY_RENDER_COMMAND_TYPE_TEXT)
            return commands.internalArray[i].boundingBox.width;
    return -1;
}

static void requires_initialized_renderer_and_clay(void)
{
    char error[256] = {0};
    Glase_Renderer uninitialized;
    memset(&uninitialized, 0, sizeof(uninitialized));
    start_clay();
    CHECK(!glase_use_system_font(&uninitialized, error, sizeof(error)));
    CHECK(error[0] != 0);
    CHECK(!glase_use_system_font(NULL, NULL, 0));
    stop_clay();

    glase_set_fonts(&renderer, &custom_font, 1);
    error[0] = 0;
    CHECK(!glase_use_system_font(&renderer, error, sizeof(error)));   /* no Clay context */
    CHECK_STR_CONTAINS(error, "Clay");
    CHECK(renderer.fonts == &custom_font && renderer.font_count == 1);
    CHECK(renderer.system_font == NULL);
}

#ifdef __linux__
static void failure_keeps_previous_fonts(void)
{
    /* An empty Fontconfig configuration has no fonts to match. */
    char path[] = "/tmp/glase-empty-fontsXXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    if (fd < 0)
        return;
    const char *xml = "<?xml version=\"1.0\"?>\n<fontconfig></fontconfig>\n";
    CHECK(write(fd, xml, strlen(xml)) == (ssize_t)strlen(xml));
    close(fd);
    const char *old = getenv("FONTCONFIG_FILE");
    char *saved = old ? strdup(old) : NULL;
    setenv("FONTCONFIG_FILE", path, 1);

    start_clay();
    glase_set_fonts(&renderer, &custom_font, 1);
    char error[256] = {0};
    bool ok = glase_use_system_font(&renderer, error, sizeof(error));
    CHECK_MSG(!ok, "expected failure with an empty font configuration");
    if (!ok) {
        CHECK(error[0] != 0);
        CHECK(renderer.fonts == &custom_font && renderer.font_count == 1);
        CHECK(renderer.system_font == NULL);
    }
    stop_clay();

    if (saved) {
        setenv("FONTCONFIG_FILE", saved, 1);
        free(saved);
    } else {
        unsetenv("FONTCONFIG_FILE");
    }
    unlink(path);
    glase_set_fonts(&renderer, NULL, 0);
    if (ok) {
        glase_destroy(&renderer);
        char e[64];
        glase_init(&renderer, e, sizeof(e));
    }
}
#endif

/* Forced atlas upload failure (HID-22). The wrapper hands the real driver an
 * invalid width, so the driver itself raises GL_INVALID_VALUE. */
static PFNGLTEXIMAGE2DPROC real_tex_image_2d;
static PFNGLDELETETEXTURESPROC real_delete_textures;
static GLsizei deleted_texture_count;
static GLuint last_deleted_texture;

static void GLAD_API_PTR count_deleted_textures(GLsizei count, const GLuint *textures)
{
    deleted_texture_count += count;
    if (count > 0)
        last_deleted_texture = textures[count - 1];
    real_delete_textures(count, textures);
}

static void GLAD_API_PTR failing_tex_image_2d(GLenum target, GLint level, GLint internal_format,
                                             GLsizei width, GLsizei height, GLint border,
                                             GLenum format, GLenum type, const void *pixels)
{
    (void)width;
    real_tex_image_2d(target, level, internal_format, -1, height, border, format, type, pixels);
}

/* Read every pending error. Return whether `wanted` was among them. */
static bool drain_gl_errors(GLenum wanted)
{
    bool seen = false;
    for (int i = 0; i < 16; ++i) {
        GLenum e = glGetError();
        if (e == GL_NO_ERROR)
            break;
        seen = seen || e == wanted;
    }
    return seen;
}

static bool use_system_font_with_failing_upload(char *error, int capacity)
{
    real_tex_image_2d = glad_glTexImage2D;
    glad_glTexImage2D = failing_tex_image_2d;
    bool ok = glase_use_system_font(&renderer, error, capacity);
    glad_glTexImage2D = real_tex_image_2d;
    return ok;
}

static void failed_upload_keeps_fonts_and_host_errors(void)
{
    /* API.md: a failed atlas upload returns false, keeps the previous font
     * registration and can leave an OpenGL error for the host to inspect.
     * OpenGL 3.3 has no way to read an error without clearing it, so GLASE
     * cannot remove its own error without risking the host's (HID-22).
     * Either way, an error the host left pending before the call must
     * still be there afterwards. */
    drain_gl_errors(GL_NO_ERROR);
    start_clay();
    glase_set_fonts(&renderer, &custom_font, 1);
    GLuint host_texture;
    glGenTextures(1, &host_texture);
    glBindTexture(GL_TEXTURE_2D, host_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);

    char error[256] = {0};
    deleted_texture_count = 0;
    real_delete_textures = glad_glDeleteTextures;
    glad_glDeleteTextures = count_deleted_textures;
    CHECK(!use_system_font_with_failing_upload(error, sizeof(error)));
    glad_glDeleteTextures = real_delete_textures;
    CHECK_INT(deleted_texture_count, 1);
    CHECK(last_deleted_texture != 0 && last_deleted_texture != host_texture);
    CHECK(!glIsTexture(last_deleted_texture) && glIsTexture(host_texture));
    CHECK_STR_CONTAINS(error, "upload");
    CHECK(renderer.fonts == &custom_font && renderer.font_count == 1);
    CHECK(renderer.system_font == NULL);
    CHECK_MSG(drain_gl_errors(GL_INVALID_VALUE),
              "the failed upload's error is documented as left for the host");
    GLint v;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &v);   CHECK_INT(v, host_texture);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &v);     CHECK_INT(v, 8);

    /* The host already has an error pending when GLASE fails. */
    glEnable(0x1234);                            /* GL_INVALID_ENUM */
    error[0] = 0;
    CHECK(!use_system_font_with_failing_upload(error, sizeof(error)));
    CHECK(error[0] != 0);
    CHECK(renderer.fonts == &custom_font && renderer.system_font == NULL);
    CHECK_MSG(drain_gl_errors(GL_INVALID_ENUM), "GLASE cleared the host's pending error");
    stop_clay();

    /* Once the upload works again, the atlas builds normally. */
    start_clay();
    CHECK_MSG(glase_use_system_font(&renderer, error, sizeof(error)), "%s", error);
    CHECK(renderer.system_font != NULL);
    CHECK_GL_OK();
    stop_clay();

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &host_texture);
    glase_set_fonts(&renderer, NULL, 0);
}

static int cmp_glyph(const void *a, const void *b)
{
    uint32_t x = ((const Glase_Glyph *)a)->codepoint, y = ((const Glase_Glyph *)b)->codepoint;
    return x < y ? -1 : x > y;
}

static void builds_sorted_latin1_atlas(void)
{
    start_clay();
    char error[256] = {0};
    CHECK_MSG(glase_use_system_font(&renderer, error, sizeof(error)), "%s", error);
    const Glase_Font *font = renderer.system_font;
    CHECK(font != NULL);
    if (!font) {
        stop_clay();
        return;
    }
    CHECK(renderer.fonts == font && renderer.font_count == 1);
    CHECK(glIsTexture(font->texture));
    CHECK(font->nominal_size > 0 && font->line_height > 0);
    CHECK(font->glyph_count > 0 && font->glyph_count <= 192);
    for (int i = 1; i < font->glyph_count; ++i)
        CHECK_MSG(font->glyphs[i - 1].codepoint < font->glyphs[i].codepoint,
                  "glyphs not sorted at %d", i);
    CHECK_INT(font->glyphs[font->glyph_count - 1].codepoint, 0xfffd);

    int missing = 0;
    for (uint32_t cp = 32; cp <= 255; ++cp) {
        /* U+00AD SOFT HYPHEN is an invisible format character that some UI
         * faces (Inter, for one) omit, so it is not counted as printable. */
        if ((cp > 126 && cp < 160) || cp == 0xad)
            continue;
        Glase_Glyph key;
        memset(&key, 0, sizeof(key));
        key.codepoint = cp;
        if (!bsearch(&key, font->glyphs, (size_t)font->glyph_count, sizeof(key), cmp_glyph)) {
            if (missing++ < 8)
                fprintf(stderr, "        system font lacks U+%04X\n", (unsigned)cp);
        }
    }
    CHECK_MSG(missing == 0, "%d printable ASCII/Latin-1 code points missing", missing);
    for (int i = 0; i < font->glyph_count; ++i) {
        const Glase_Glyph *g = &font->glyphs[i];
        CHECK(g->u0 >= 0 && g->u1 <= 1 && g->v0 >= 0 && g->v1 <= 1);
        CHECK(g->u0 <= g->u1 && g->v0 <= g->v1);
    }
    stop_clay();
}

static void registers_measurement_on_clay(void)
{
    start_clay();
    char error[256] = {0};
    CHECK(glase_use_system_font(&renderer, error, sizeof(error)));
    float hello = clay_text_width("Hello", 5);
    float hellooo = clay_text_width("Hellooo", 7);
    CHECK_MSG(hello > 0, "Clay measured \"Hello\" as %g", (double)hello);
    CHECK(hellooo > hello);
    /* An unsupported code point uses the replacement glyph's advance. */
    float cjk = clay_text_width("\xe4\xb8\x80", 3);
    float replacement = clay_text_width("\xef\xbf\xbd", 3);
    CHECK(cjk > 0);
    CHECK_NEAR(cjk, replacement, 1e-4);

    /* Switching to a custom table and back resets Clay's measure cache. */
    glase_set_fonts(&renderer, &custom_font, 1);
    Clay_ResetMeasureTextCache();
    CHECK_NEAR(clay_text_width("A", 1), 7 * 3.2, 1e-3);
    CHECK(glase_use_system_font(&renderer, NULL, 0));
    CHECK(clay_text_width("A", 1) != (float)(7 * 3.2));
    stop_clay();
}

static void reuses_atlas_until_destroy(void)
{
    start_clay();
    CHECK(glase_use_system_font(&renderer, NULL, 0));
    const Glase_Font *first = renderer.system_font;
    GLuint texture = first ? first->texture : 0;
    CHECK(glase_use_system_font(&renderer, NULL, 0));
    CHECK(renderer.system_font == first);
    CHECK(renderer.system_font && renderer.system_font->texture == texture);
    stop_clay();

    Glase_Font host_font = custom_font;
    glGenTextures(1, &host_font.texture);
    glBindTexture(GL_TEXTURE_2D, host_font.texture);
    glBindTexture(GL_TEXTURE_2D, 0);
    glase_set_fonts(&renderer, &host_font, 1);
    deleted_texture_count = 0;
    real_delete_textures = glad_glDeleteTextures;
    glad_glDeleteTextures = count_deleted_textures;
    glase_destroy(&renderer);
    glase_destroy(&renderer);
    glad_glDeleteTextures = real_delete_textures;
    CHECK_INT(deleted_texture_count, 1);
    CHECK_INT(last_deleted_texture, texture);
    CHECK(!glIsTexture(texture));
    CHECK(renderer.system_font == NULL && renderer.fonts == NULL);
    CHECK(glIsTexture(host_font.texture));
    glDeleteTextures(1, &host_font.texture);
    char error[256];
    CHECK(glase_init(&renderer, error, sizeof(error)));
}

static void atlas_upload_preserves_host_unpack_state(void)
{
    glase_destroy(&renderer);           /* force a fresh atlas */
    char error[256];
    CHECK(glase_init(&renderer, error, sizeof(error)));
    GLuint host_texture, host_buffer;
    glGenTextures(1, &host_texture);
    glBindTexture(GL_TEXTURE_2D, host_texture);
    glGenBuffers(1, &host_buffer);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, host_buffer);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 13);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 2);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 3);

    start_clay();
    CHECK(glase_use_system_font(&renderer, error, sizeof(error)));
    stop_clay();
    GLint v;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &v);       CHECK_INT(v, host_texture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &v); CHECK_INT(v, host_buffer);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &v);         CHECK_INT(v, 8);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &v);        CHECK_INT(v, 13);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &v);       CHECK_INT(v, 2);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &v);         CHECK_INT(v, 3);
    CHECK_GL_OK();
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteBuffers(1, &host_buffer);
    glDeleteTextures(1, &host_texture);
}

static void renders_visible_text(void)
{
    start_clay();
    CHECK(glase_use_system_font(&renderer, NULL, 0));
    Render_Target target = render_target(200, 60);
    render_clear(&target, 0, 0, 0, 1);
    Clay_SetLayoutDimensions(render_size(200, 60));
    Clay_BeginLayout();
    CLAY({.id = CLAY_ID("root"), .layout.padding = CLAY_PADDING_ALL(8)}) {
        CLAY_TEXT(CLAY_STRING("Hamburgefonstiv"),
                  CLAY_TEXT_CONFIG({.fontSize = 24, .textColor = {255, 255, 255, 255}}));
    }
    Clay_RenderCommandArray commands = Clay_EndLayout();
    glase_draw(&renderer, commands, render_size(200, 60), 200, 60);
    CHECK_GL_OK();
    static unsigned char pixels[200 * 60 * 4];
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, 200, 60, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    int lit = 0, lit_outside = 0;
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 200; ++x)
            if (pixels[(y * 200 + x) * 4] > 128) {
                ++lit;
                if (x < 6 || 60 - 1 - y < 6)    /* left of and above the padding */
                    ++lit_outside;
            }
    CHECK_MSG(lit > 100, "only %d lit pixels", lit);
    CHECK_INT(lit_outside, 0);
    render_free(&target);
    stop_clay();
}

int main(void)
{
    if (!render_open())
        return RENDER_SKIP;
    char error[512] = {0};
    if (!glase_init(&renderer, error, sizeof(error))) {
        fprintf(stderr, "glase_init failed: %s\n", error);
        render_close();
        return 1;
    }
    CHECK_RUN(requires_initialized_renderer_and_clay);
#ifdef __linux__
    CHECK_RUN(failure_keeps_previous_fonts);
#endif
    CHECK_RUN(failed_upload_keeps_fonts_and_host_errors);
    CHECK_RUN(builds_sorted_latin1_atlas);
    CHECK_RUN(registers_measurement_on_clay);
    CHECK_RUN(reuses_atlas_until_destroy);
    CHECK_RUN(atlas_upload_preserves_host_unpack_state);
    CHECK_RUN(renders_visible_text);
    glase_destroy(&renderer);
    render_close();
    return check_finish("system_font");
}
