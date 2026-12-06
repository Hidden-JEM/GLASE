# GLASE

GLASE is a header-only OpenGL renderer for Clay. Use it to draw a Clay UI in an
existing C or C++ application's OpenGL context, or in a standalone GUI. The host
owns its window, input, OpenGL loader, and frame loop. The demo uses GLFW and GLAD.

## Draw a Clay layout

Add `include/glase.h` and Clay v0.14's `clay.h` to your include paths. Include
`glase.h` wherever you use the renderer and define `GLASE_IMPLEMENTATION` before
including it in exactly one translation unit. Define `CLAY_IMPLEMENTATION` in
exactly one translation unit if your application does not already provide Clay.
Provide your existing GLAD 2 OpenGL headers and implementation.
If you use GLAD's single-header mode in the same file, undefine
`GLAD_GL_IMPLEMENTATION` after including `glad/gl.h` so GLASE can include
the GLAD declarations without emitting the implementation again.

1. Make an OpenGL 3.3 core or newer context current and load its functions with GLAD.
2. Zero-initialize a `Glase_Renderer` and call `glase_init`.
3. Build a Clay layout each frame and pass the result of `Clay_EndLayout()` to
   `glase_draw`, along with the dimensions used for layout and the current
   framebuffer size in pixels. The renderer uses the currently bound draw
   framebuffer. The host chooses when to clear and present it.
4. Call `glase_destroy` with the context current before destroying the context.

GLASE draws rectangle fills and borders with per-corner radii, per-side border
widths, and alpha. It applies nested Clay scissor commands in order and restores
the host's scissor box and enable state after drawing. Use a single viewport
and color draw buffer with global blend factors and equations. Text and images
are future work.

## Build the GLFW demo

[`examples/glfw_demo.c`](examples/glfw_demo.c) shows how to set up a GLFW
window, load OpenGL, and render a Clay layout through GLASE. It also serves as
the test harness. To integrate GLASE into your own application, use the headers
and your own entry point.

Install a C11 compiler, CMake 3.27 or newer, OpenGL development libraries and
drivers, and GLFW 3.3 or newer with its CMake package. The GLFW package supplies
both the headers and the library. Place Clay v0.14's `clay.h` and a GLAD 2
single-header OpenGL 3.3 loader in separate include directories. The demo uses
the GLAD header as `glad/gl.h` and defines its implementation in the demo source.

A pinned set of headers for the demo is [Clay v0.14](https://github.com/nicbarker/clay/blob/v0.14/clay.h)
and the [GLAD 2 header distributed with GLFW 3.4](https://github.com/glfw/glfw/blob/3.4/deps/glad/gl.h).

```sh
cmake -S . -B build -DGLASE_CLAY_INCLUDE_DIR=/path/to/clay-include -DGLASE_GLAD_INCLUDE_DIR=/path/to/glad-include
cmake --build build
./build/glase_demo
./build/glase_demo --check
```

Use the path to `glase_demo.exe` on Windows (usually `build/Debug/glase_demo.exe` with a
multi-config generator). Scroll over the striped panel with the mouse wheel.
The check opens a window and samples UI pixels on the
first frame, after a resize, and with layout dimensions scaled independently of
the framebuffer. It checks rounded corners, border widths, nested clip
intersections, host scissor restoration, and scroll input.

The demo was verified with GLFW 3.3.6 on WSL and the pinned headers above.

## Contributing

Use [GitHub Issues](https://github.com/Hidden-JEM/GLASE/issues) to report a bug
or propose a change. To contribute from a fork, use a branch name of your choice
and open a pull request against `main`. If it fixes an existing GitHub issue,
include `Fixes #123` in the PR description with the actual issue number.

Use `dev/HID-<issue>-<summary>` for development branches in the GLASE
repository and `rel/<product>-v<major>.<minor>.<patch>` for release branches.

## Licenses

- GLASE uses the [MIT license](LICENSE).
- Clay uses the [zlib/libpng license](https://github.com/nicbarker/clay/blob/v0.14/LICENSE.md).
- GLFW uses the [zlib/libpng license](https://github.com/glfw/glfw/blob/3.4/LICENSE.md).
- The [demo's GLAD header](https://github.com/glfw/glfw/blob/3.4/deps/glad/gl.h)
  lists its license terms in the file header.
