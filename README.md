# GLASE

**GL Adapter for Styled Elements**: the glaze for your Clay.

GLASE is a header-only OpenGL renderer for Clay. Use it to draw a Clay UI in an
existing C or C++ application's OpenGL context, or in a standalone GUI. The host
owns its window, input, OpenGL loader, and frame loop. The demo uses GLFW and GLAD.

## Draw a Clay layout

Start with the [GLASE API guide](API.md) for a minimal C integration and
instructions for drawing text and images. Copy the full GLASE `include/` tree
into your project, preserving its directory layout, and put that directory on
the compiler's include path. Continue to include `glase.h` and define
`GLASE_IMPLEMENTATION` in one source file. Each frame, build the UI in Clay and
pass the commands from
`Clay_EndLayout()` to `glase_draw` with the layout and framebuffer dimensions.

## Supported platforms and dependencies

GLASE 0.1.0 supports Windows and Linux. The test suite runs in CI with GCC on
Linux and MSVC on Windows, and the full suite, including the OpenGL tests, was
run natively on both. macOS is not supported. Forks are welcome to add it.

| Dependency | Required for | Tested version |
| --- | --- | --- |
| OpenGL 3.3 core context | Drawing | Mesa llvmpipe on Linux, native drivers on Windows |
| [Clay](https://github.com/nicbarker/clay/blob/v0.14/clay.h) | Layout and render commands | v0.14 |
| GLAD 2 OpenGL loader | Drawing | The [`gl.h` distributed with GLFW 3.4](https://github.com/glfw/glfw/blob/3.4/deps/glad/gl.h) |
| GDI (Windows SDK) | Optional system fonts on Windows | Windows SDK with MSVC |
| Fontconfig and FreeType | Optional system fonts on Linux | The distro's packages |
| GLFW 3.3 or newer, CMake 3.27 or newer | The demos and tests only | GLFW 3.3.6 on Linux |

GLASE has a known limitation with Clay v0.14: wrapped text that uses
`letterSpacing` is offset from its alignment. See
[the API guide](API.md#text-with-a-custom-atlas) and the [changelog](CHANGELOG.md).

## Language compatibility

The following configurations were verified with GCC 11.4 using strict
language modes and Clay v0.14.

| Host language | Integration | Verification |
| --- | --- | --- |
| C99 | Include Clay and GLASE directly in C. | Built and ran the demo checks. |
| C++20 | Include Clay and GLASE directly in C++. | Built and ran a two-translation-unit consumer. |
| C90, C++98, C++11 | Compile Clay and GLASE in a separate C translation unit and expose a C interface to the host. | Each host ran the demo checks through a C entry point. |

Clay v0.14's header rejects strict C++11 and C++17 compilation with GCC. For
those applications, keep the Clay and GLASE headers in the C translation unit
and declare the interface with `extern "C"` on the C++ side. Older compiler
releases have not been tested.

Check the version you compiled against with `GLASE_VERSION_MAJOR`,
`GLASE_VERSION_MINOR`, `GLASE_VERSION_PATCH`, `GLASE_VERSION_STRING`, or
`GLASE_VERSION`, which is `major * 10000 + minor * 100 + patch`.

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

The demo builds by default when GLASE is the top-level CMake project. Pass
`-DGLASE_BUILD_EXAMPLES=OFF` to configure only the `glase::glase` target. To
use GLASE from another CMake project, see
[the API guide](API.md#with-cmake).

Use the path to `glase_demo.exe` on Windows (usually `build/Debug/glase_demo.exe` with a
multi-config generator). Run without `--check` to keep the demo open and see the
GLASE TEXT title. Scroll over the striped panel with the mouse wheel.
The check opens a window briefly and samples UI pixels on the
first frame, after a resize, and with layout dimensions scaled independently of
the framebuffer. It checks image orientation, blending and clipping, text
measurement and wrapping, rounded corners, border widths, nested clip
intersections, host scissor restoration, and scroll input.

Adjacent square-corner fills are submitted together in batches of up to 64
rectangles. GLASE flushes the batch before a scissor change or a different draw
command so translucent fills still blend in Clay's order. The demo's check
counts OpenGL draw calls for a 132-rectangle scene with two clips.

The demo was verified with the pinned headers above on Linux with GLFW 3.3.6
and on Windows.

To try [system fonts](API.md#text-with-the-system-font), pass
`-DGLASE_BUILD_SYSTEM_FONT_DEMO=ON` when configuring CMake and run
`glase_system_font_demo`. The optional Linux backend uses the distro's
Fontconfig and FreeType packages. FreeType offers the
[FreeType License](https://freetype.org/license) as a permissive option.
Windows uses GDI through the Windows SDK.

The [standalone GUI tests](tests/gui/README.md) exercise GLASE in a file
browser and settings panel, with a C99 frontend and a C++11 state model.

## Renderer implementation

`glase.h` declares the public API and loads the private headers in
`include/glase/detail/` when `GLASE_IMPLEMENTATION` is defined.

- `renderer.h` owns shaders and OpenGL renderer resources.
- `draw.h` dispatches Clay commands, batches rectangles, applies clipping, and
  saves and restores the host's OpenGL draw state.
- `text.h` registers fonts, measures text, and draws glyphs.
- `system_font.h` builds and registers the optional system font atlas.
  `system_font_windows.h` and `system_font_linux.h` load and rasterize the
  platform's font.

Each private header starts with what it provides and what it uses, and fails
to compile with a message naming the fix if it is included directly or out of
order. `system_font.h` documents the contract a platform backend implements:
font metrics, the glyph callback's pixel stride and bounds, and who owns what.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the full guidelines and
[SECURITY.md](SECURITY.md) to report a vulnerability privately. Support is
best effort.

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
