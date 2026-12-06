# GLASE GUI tests

Workbench is a desktop test application with two original interfaces based
on familiar file managers and system settings panels. The C99 frontend uses
Clay for layout, GLASE for rendering, GLFW for the window and input, and
GLAD 2 for OpenGL entry points. The C++11 state model exposes a small C
interface.

- **Files** has a location sidebar, a file table, and a details pane. Click
  a location to browse it and click a row or use Up and Down to select a file.
  The entries are fixtures, and browsing them requires no filesystem access.
- **Settings** has three controls that update both views. Switch the color
  theme, choose compact rows, and include or hide dotfiles. Press Tab to switch
  between Files and Settings, or Escape to close the window.

## Build and run

Use the OpenGL, GLFW, Clay v0.14, and GLAD 2 prerequisites from the
[project README](../../README.md). Workbench loads the default system font
with `glase_use_system_font()`. Windows uses the Windows SDK. Linux and WSL
require the Fontconfig and FreeType development packages, named
`libfontconfig1-dev` and `libfreetype6-dev` on Ubuntu. Run the app without a
font path to use the system default.

From the GLASE repository root:

```sh
cmake -S tests/gui -B build/gui-tests \
  -DGLASE_CLAY_INCLUDE_DIR=/path/to/clay-include \
  -DGLASE_GLAD_INCLUDE_DIR=/path/to/glad-include
cmake --build build/gui-tests
./build/gui-tests/glase_gui_tests
```

On Windows, use the path to `glase_gui_tests.exe`, usually under
`build/gui-tests/Debug` with a multi-config generator.

Append `--check` to render both views, exercise the location picker, file
selection, and settings, then exit. The check verifies output pixels, a
window resize, and the effects of the settings on the file view. Without the
flag, the window stays open for manual testing.
