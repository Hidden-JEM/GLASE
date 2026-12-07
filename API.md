# GLASE API guide

GLASE consumes Clay v0.14 render commands and draws them into the host's
current OpenGL draw framebuffer. The host supplies an OpenGL 3.3 core context
with GLAD 2 loaded and owns the window, input, frame loop, and presentation.
See the [GLFW example](examples/glfw_demo.c) for those pieces together.

This guide describes GLASE 0.1.0, which supports Windows and Linux. macOS is
not supported, and forks are welcome to add it. The tested versions are Clay
v0.14 and the GLAD 2 `gl.h` distributed with GLFW 3.4. Optional system fonts
use GDI on Windows and Fontconfig with FreeType on Linux. See
[supported platforms and dependencies](README.md#supported-platforms-and-dependencies).

## Add GLASE to your application

- Copy the full GLASE `include/` tree, preserving its directory layout, and put
  that directory and Clay's `clay.h` on your include path. Include `glase.h`
  from application code. The translation unit that compiles GLASE also needs
  GLAD's `glad/gl.h`.
- Define `GLASE_IMPLEMENTATION` in one translation unit before including
  `glase.h`. Define `CLAY_IMPLEMENTATION` in one translation unit if the host
  doesn't already provide Clay. These can be the same source file.
- Compile that source into your application and supply your OpenGL and GLAD
  setup. Adding GLASE requires no separate library target or GLFW dependency.
  If you emit single-header GLAD in the same file, undefine
  `GLAD_GL_IMPLEMENTATION` immediately after including `glad/gl.h`.
- For an older C++ host, keep both headers in a C99 translation unit and
  expose your own C functions with `extern "C"` declarations on the C++ side.
  See [tested language modes](README.md#language-compatibility).

### With CMake

Add the GLASE directory with `add_subdirectory` or `FetchContent` and link
`glase::glase`. The target carries GLASE's include path and C99 requirement.
Your project still supplies Clay, GLAD and OpenGL, through its own targets or
by setting `GLASE_CLAY_INCLUDE_DIR` and `GLASE_GLAD_INCLUDE_DIR`, and one of
your sources defines `GLASE_IMPLEMENTATION`. The base target needs no GLFW or
font package, and the demos build only when GLASE is the top-level project.

```cmake
add_subdirectory(third_party/glase)
target_link_libraries(my_app PRIVATE glase::glase my_clay my_glad)
```

For [system fonts](#text-with-the-system-font), set
`GLASE_ENABLE_SYSTEM_FONTS` to `ON` before adding the directory and link
`glase::system_font` instead. It defines `GLASE_ENABLE_SYSTEM_FONTS` and links
GDI on Windows or Fontconfig and FreeType on Linux. On other platforms the
configure step stops with: "GLASE system fonts are supported on Windows and
Linux. Forks are welcome to add support for other platforms." A build without
CMake that defines `GLASE_ENABLE_SYSTEM_FONTS` stops with the same message at
compile time.

## Draw a panel

This example assumes one Clay context. Call `ui_init` on a zero-initialized
`Ui` after making the host's OpenGL context current and loading GLAD. Call
`ui_draw` after the host selects and clears its draw framebuffer and before
it presents the frame. Call `ui_destroy` while the renderer's context is
still current.

```c
#include <stdio.h>
#include <stdlib.h>

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

typedef struct Ui {
    Glase_Renderer renderer;
    void *arena_memory;
} Ui;

static void report_clay_error(Clay_ErrorData error)
{
    fprintf(stderr, "Clay: %.*s\n", (int)error.errorText.length,
            error.errorText.chars);
}

bool ui_init(Ui *ui, Clay_Dimensions layout_size)
{
    char error[512] = {0};
    if (!glase_init(&ui->renderer, error, sizeof(error))) {
        fprintf(stderr, "GLASE initialization failed: %s\n", error);
        return false;
    }

    uint32_t capacity = Clay_MinMemorySize();
    ui->arena_memory = malloc(capacity);
    if (!ui->arena_memory) {
        glase_destroy(&ui->renderer);
        return false;
    }

    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, ui->arena_memory),
                    layout_size,
                    (Clay_ErrorHandler){ .errorHandlerFunction = report_clay_error });
    return true;
}

void ui_draw(Ui *ui, Clay_Dimensions layout_size, int pixel_width, int pixel_height)
{
    if (pixel_width <= 0 || pixel_height <= 0 ||
        layout_size.width <= 0 || layout_size.height <= 0)
        return;

    Clay_SetLayoutDimensions(layout_size);
    Clay_BeginLayout();
    CLAY({
        .layout.sizing = { CLAY_SIZING_FIXED(180), CLAY_SIZING_FIXED(72) },
        .backgroundColor = { 51, 98, 184, 255 },
        .cornerRadius = CLAY_CORNER_RADIUS(12)
    }) {}

    glase_draw(&ui->renderer, Clay_EndLayout(), layout_size, pixel_width, pixel_height);
}

void ui_destroy(Ui *ui)
{
    glase_destroy(&ui->renderer);
    Clay_SetCurrentContext(NULL);
    free(ui->arena_memory);
    ui->arena_memory = NULL;
}
```

Use the same `layout_size` for Clay and GLASE. Pass the actual target
framebuffer dimensions in pixels as the last two arguments, even when the
layout dimensions match the window size. For example, an 800 × 600 layout
might be drawn to a 1600 × 1200 framebuffer. Build a fresh command list each
frame and render it before beginning the next Clay layout. For pointer input
and scrolling, feed events to Clay before layout as in the GLFW example.

## API reference

| Function | Contract |
| --- | --- |
| `glase_init(renderer, error, error_capacity)` | Initializes a zero-initialized renderer. The renderer owns its GL program and vertex array. A failure returns `false`. Pass `NULL, 0` to omit diagnostics. |
| `glase_draw(renderer, commands, layout_size, framebuffer_width, framebuffer_height)` | Draws Clay commands in order to the bound draw framebuffer. The call borrows the commands and finishes submitting them before returning. Empty commands and nonpositive dimensions are skipped. |
| `glase_use_system_font(renderer, error, error_capacity)` | With system font support enabled, selects the installed UI face as font ID 0, registers Clay's measurement callback, and resets its measurement cache. Requires initialized GLASE and a current Clay context. Returns `false` on failure and leaves the previous font registration in place. A failed atlas upload can leave an OpenGL error for the host to inspect. |
| `glase_set_fonts(renderer, fonts, count)` | Registers a borrowed array indexed by Clay's `fontId`. Pass `NULL, 0` to clear it. |
| `glase_measure_text(text, config, renderer)` | Accepts a Clay string slice and font settings and returns the text dimensions in layout units. Pass the renderer as the callback's user data. Measurement does not issue OpenGL calls. |
| `glase_destroy(renderer)` | Releases GLASE's GL objects and clears the borrowed font registration. The host releases its own textures and Clay arena. |

Treat `Glase_Renderer` fields as implementation details. Keep an initialized
instance at a stable address while Clay holds it as callback user data. Use
and destroy the renderer with its owning OpenGL context current.

## Text with the system font

Define `GLASE_ENABLE_SYSTEM_FONTS` before including `glase.h` in the
implementation file and any caller of `glase_use_system_font`. After
`glase_init` and `Clay_Initialize`, call the helper once with the renderer's
OpenGL context current. Then use the default Clay font ID:

```c
if (!glase_use_system_font(&ui.renderer, error, sizeof error)) {
    fprintf(stderr, "GLASE font setup: %s\n", error);
    return false;
}

/* Inside a Clay layout. */
CLAY_TEXT(CLAY_STRING("Welcome"), CLAY_TEXT_CONFIG({
    .fontSize = 18,
    .textColor = {240, 244, 248, 255}
}));
```

The helper uses the Windows UI face through GDI or the Linux `sans-serif`
match through Fontconfig and FreeType. Windows builds link `User32` and
`Gdi32`. Linux and WSL builds use the distro's Fontconfig and FreeType
development packages. The helper rasterizes installed fonts in memory and
reuses the atlas until `glase_destroy`. It covers printable ASCII and
Latin-1, with a replacement glyph for other code points. Keep the initialized
renderer at a stable address and stop laying out text with its callback
before destroying it.

With CMake, link `glase::system_font` as described in
[Add GLASE to your application](#with-cmake).

Enable `GLASE_BUILD_SYSTEM_FONT_DEMO` in CMake and run
`glase_system_font_demo` to try this path without a font file argument.
Its source is [the system font example](examples/system_font_demo.c).

## Text with a custom atlas

Register the font table before laying out any text:

```c
glase_set_fonts(&ui.renderer, fonts, font_count);
Clay_SetMeasureTextFunction(glase_measure_text, &ui.renderer);
```

- `Glase_Font` points to a host-owned `GL_TEXTURE_2D` coverage atlas and a
  glyph array sorted by Unicode code point. `nominal_size` and `line_height`
  describe the size at which the metrics were generated. The red channel
  stores coverage from zero to one.
- `Glase_Glyph` describes the advance, offsets, drawable size, and UVs for one
  code point. Offsets are from the pen and the top of the natural line. A
  space can have an advance and zero drawable size. GLASE scales the metrics
  by Clay's requested font size divided by `nominal_size`.
- GLASE measures and renders UTF-8 code points using the same advances and
  letter spacing. Direct calls to `glase_measure_text` include one spacing
  increment after every decoded code point, including the last. Empty slices
  have zero width. Clay accounts for trailing spacing when measuring a
  natural line. GLASE uses U+FFFD for missing glyphs and maximal subparts of
  malformed UTF-8 when the atlas includes that entry. Clay wraps and positions
  the lines. This path covers simple text without shaping, kerning, or
  bidirectional layout.
- Known Clay v0.14 limitation (GLASE 0.1.0 ships with it): when text with `letterSpacing` wraps, Clay
  computes each wrapped line wider than the drawn text by a multiple of
  `letterSpacing`, about one per word. Left-aligned lines are placed
  correctly. Centered lines drift left by half that excess and right-aligned
  lines by all of it, and lines can wrap before they fill the container. The fix is in Clay
  ([nicbarker/clay#642](https://github.com/nicbarker/clay/pull/642)), not in
  GLASE's measurement. Unwrapped text is positioned correctly.

Supply counts that match the borrowed font and glyph arrays. Keep the font
table, glyph arrays, and textures valid through layout and draw. The host
builds or loads the atlas and sets its sampling parameters.
If you swap font tables after laying out text, call
`Clay_ResetMeasureTextCache()` on the affected Clay context before the next
layout. The custom atlas path also works with system font support disabled.
See the [demo bitmap atlas](examples/demo_font.h) for a small working example.

## Images

Set Clay's `.image.imageData` to the address of a `Glase_Image` descriptor.
The host owns the descriptor and the straight-alpha RGBA `GL_TEXTURE_2D` it
names. Both must remain valid through `glase_draw`.

```c
Glase_Image icon = {
    .texture = icon_texture,
    .u0 = 0.0f, .v0 = 1.0f, .u1 = 1.0f, .v1 = 0.0f
};
CLAY({
    .layout.sizing = {CLAY_SIZING_FIXED(48), CLAY_SIZING_FIXED(48)},
    .image.imageData = &icon
}) {}
```

The UV pairs mark the top-left and bottom-right image corners. The example
maps the full texture with its top edge at `v = 1`. Swap the V values if the
first uploaded row is the image's top row. An all-zero Clay background color
leaves the image untinted. Other colors multiply the texture's color and alpha.

## OpenGL drawing contract

GLASE handles rectangle fills, borders, nested scissor commands, text, and
images. Other Clay commands, including custom commands, are skipped. The
renderer preserves command order, including when it batches consecutive
square-corner rectangle fills.

Use one viewport and one color draw buffer with global blend factors and
equations. GLASE uses the full supplied framebuffer as its viewport during
the UI pass. Clay's scissor commands define clipping within that pass. GLASE
saves and restores the host's viewport, scissor box and enable state, program,
vertex array, color mask, blend settings, and other raster state it changes.
Text and image drawing also restore the active texture unit and the unit-zero
2D texture and sampler bindings. The host controls the framebuffer binding,
clear, and swap.
