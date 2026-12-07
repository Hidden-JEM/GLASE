# Changelog

All notable changes to GLASE are listed here. GLASE uses
[semantic versioning](https://semver.org/). Before 1.0.0, a minor release can
change the API.

## [0.1.0] - Unreleased

The first release of GLASE, a header-only OpenGL 3.3 renderer for Clay.

### Supported

- Windows (MSVC) and Linux (GCC). macOS is not supported, and forks are
  welcome to add it.
- An OpenGL 3.3 core context with a GLAD 2 loader, tested with the `gl.h`
  distributed with GLFW 3.4.
- Clay v0.14.

### Added

- Header-only renderer: include `glase.h` and define `GLASE_IMPLEMENTATION`
  in one translation unit.
- Clay rectangles, rounded corners, borders, nested scissor clipping, images
  from host OpenGL textures, and text from host font atlases.
- Batching of adjacent square-corner rectangles. The demo's 132-rectangle
  scene with two clips takes 4 draw calls instead of 132.
- Text measurement for Clay, with UTF-8 decoding and U+FFFD for missing glyphs
  and malformed input.
- Optional system fonts through GDI on Windows and Fontconfig with FreeType
  on Linux.
- The host's OpenGL draw state is saved and restored around each draw.
- CMake targets `glase::glase` and `glase::system_font`.
- Version macros: `GLASE_VERSION_MAJOR`, `GLASE_VERSION_MINOR`,
  `GLASE_VERSION_PATCH`, `GLASE_VERSION_STRING`, and `GLASE_VERSION`.
- A GLFW demo, a system font demo, standalone GUI tests, and a CTest suite
  that runs in CI on Linux and Windows.

### Known limitations

- Clay v0.14 computes wrapped lines too wide when text uses `letterSpacing`.
  Centered and right-aligned wrapped lines are offset left, and lines can wrap
  early. Unwrapped text and left-aligned lines are correct. The fix is in Clay,
  in [nicbarker/clay#642](https://github.com/nicbarker/clay/pull/642). See
  [the API guide](API.md#text-with-a-custom-atlas).
- Clay v0.14's header does not compile as strict C++11 or C++17 with GCC.
  Compile Clay and GLASE in a C translation unit for those hosts.
- Text has no shaping, kerning, or bidirectional layout. The system font atlas
  covers printable ASCII and Latin-1.

[0.1.0]: https://github.com/Hidden-JEM/GLASE/releases/tag/v0.1.0
