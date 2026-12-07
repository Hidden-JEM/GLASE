# GLASE tests

This suite checks GLASE against what the [README](../README.md),
[API guide](../API.md), and `glase.h` promise. It is a standalone CMake
project, like the [GUI tests](gui/README.md). It shares the platform font
link setup with the root project through
[`cmake/GlaseSystemFont.cmake`](../cmake/GlaseSystemFont.cmake). The GUI workbench remains a separate manual and `--check` test.

| Suite | Needs | Covers |
| --- | --- | --- |
| `unit.utf8` | Clay and GLAD headers | UTF-8 decoding: every sequence length, overlong forms, surrogates, values above U+10FFFF, truncation at the end of a slice, and recovery after bad bytes |
| `unit.measure` | Clay and GLAD headers | `glase_measure_text` and `glase_set_fonts`: scaling, letter spacing, U+FFFD fallback, invalid font IDs and fonts, empty text, no GL calls, Clay's text boxes against the width GLASE draws, and forced-wrap left, centered and right alignment at letter spacing 0, 3 and 6 |
| `unit.api` | Clay and GLAD headers | `glase_init` and `glase_destroy`: diagnostics with `NULL, 0` and small buffers, every failure path releasing its GL objects, repeated destroy, and `glase_draw` skipping bad sizes and empty commands without GL calls |
| `unit.draw` | Clay and GLAD headers | Command dispatch: batches of up to 64 in Clay order, flushes before scissors and other commands, the README's 4-draw scene, scissor mapping, rounding, intersection, single-axis and unbalanced clips, nesting past 16 levels, radius clamping, border widths, glyph placement, and image UVs and tint |
| `unit.private_headers` | Clay and GLAD headers | Including a `glase/detail/` header directly, or before the headers it needs, fails to compile with a diagnostic that names the fix. Each case is a compile-only target outside `ALL` that the test builds and expects to fail |
| `unit.system_glyphs` | Fontconfig and FreeType on Linux, GDI on Windows | The platform font backend without a GPU: space and no-break space keep their advance with an empty box and no pixels, visible glyphs fit their atlas cell, and every printable ASCII and Latin-1 code point except U+00AD is extracted. Also the atlas layout derived from its named code point ranges and cell padding, and the `?` fallback when a font lacks U+FFFD |
| `render.pixels` | GLFW and OpenGL 3.3 | Pixels for fills, blending order across batches, each rounded corner, borders, images and tint, text coverage, clipping, and layout-to-framebuffer scaling. It also checks that every documented piece of host state is restored and that hostile host state doesn't change the output |
| `render.system_font` | Also Fontconfig and FreeType on Linux, or GDI on Windows | `glase_use_system_font`: preconditions, keeping the previous fonts on failure (Linux only), a forced atlas upload failure that keeps any OpenGL error the host already had pending, a sorted ASCII and Latin-1 atlas with U+FFFD, Clay measurement, atlas reuse, restored unpack state, and visible text |

The unit tests compile GLASE into the test file and replace GLAD's function
pointers with a recording fake GL ([`common/fake_gl.h`](common/fake_gl.h)).
They run without a GPU or window and build with AddressSanitizer and
UndefinedBehaviorSanitizer by default. Turn that off with
`-DGLASE_TEST_SANITIZE=OFF`.

## Build and run

Use the Clay v0.14 and GLAD 2 headers from the
[project README](../README.md#build-the-glfw-demo). From the repository root:

```sh
cmake -S tests -B build/tests \
  -DGLASE_CLAY_INCLUDE_DIR=/path/to/clay-include \
  -DGLASE_GLAD_INCLUDE_DIR=/path/to/glad-include
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

On a Linux machine without a display, run the last step as
`xvfb-run -a ctest --test-dir build/tests --output-on-failure`. The OpenGL
tests report as skipped when no context is available. Run `ctest -L unit`
for only the tests that need no GPU. Pass `-DGLASE_TEST_RENDER=OFF` or
`-DGLASE_TEST_SYSTEM_FONT=OFF` to skip building those suites.

### Wrapped text and Clay's letter spacing

`wrapped_lines_align_with_letter_spacing` in `unit.measure` expects every
wrapped line within one framebuffer pixel of its alignment. Clay v0.14 sizes
wrapped lines too wide by a multiple of `letterSpacing`, so centered and
right-aligned lines with spacing miss. The test accepts that miss only when
it equals the excess in Clay's box, and it prints a note. GLASE must still
draw each line at its box's left edge with its natural width. To check a
newer Clay, build with `-DCMAKE_C_FLAGS=-DGLASE_TEST_STRICT_WRAP`, which turns
the known Clay defect into failures.

## Platforms

The suite was verified on Linux with Mesa (llvmpipe) under Xvfb, GCC, GLFW
3.3, and the unit tests built with AddressSanitizer and
UndefinedBehaviorSanitizer. On Windows, every CTest case, including
`render.pixels` and `render.system_font` with the GDI backend, passed in a
native MSVC build. macOS is not supported. Forks are welcome to add it.

## Continuous integration

[`.github/workflows/tests.yml`](../.github/workflows/tests.yml) runs on pull
requests and pushes to `main`. The Linux job builds the suite with GCC and the
sanitizers, runs every CTest case under Xvfb with Mesa's llvmpipe renderer,
and then runs the demo and workbench `--check` commands. CTest counts a test
that exits with 77 as passed, so the job also reads CTest's JUnit report and
fails if any expected test was skipped or missing. When you add a test, add its
name to `EXPECTED_TESTS` in the workflow.

## CMake consumer checks

[`cmake/consumer`](cmake/consumer) is a host project that adds GLASE with
`add_subdirectory`, supplies its own Clay and GLAD targets, and links
`glase::glase` (or `glase::system_font` with `-DCONSUMER_SYSTEM_FONT=ON`)
from two translation units, one of which defines `GLASE_IMPLEMENTATION`. Set
`CONSUMER_CLAY_DIR` and `CONSUMER_GLAD_DIR` to the header directories. CI
configures the base variant with `CMAKE_DISABLE_FIND_PACKAGE_<name>` for
OpenGL, GLFW, Fontconfig and FreeType, so any new package requirement fails.

[`cmake/check_unsupported_platform.cmake`](cmake/check_unsupported_platform.cmake)
configures the root project and the workbench with `CMAKE_SYSTEM_NAME=Darwin`
and system fonts enabled. It passes when each configure fails with the
documented diagnostic before probing a compiler or package. It needs no Mac:

```sh
cmake -DBINARY_DIR=build/darwin-check -P tests/cmake/check_unsupported_platform.cmake
```
