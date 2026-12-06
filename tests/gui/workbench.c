/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#undef GLAD_GL_IMPLEMENTATION

#define CLAY_IMPLEMENTATION
#include <clay.h>

#define GLASE_IMPLEMENTATION
#include <glase.h>

#include "model.h"

typedef struct Palette {
    Clay_Color canvas, panel, inset, line, ink, muted, accent, selected, accent_ink;
} Palette;

static const Palette dark = {
    {16, 22, 30, 255}, {24, 33, 45, 255}, {31, 42, 55, 255},
    {47, 62, 76, 255}, {235, 241, 245, 255}, {163, 181, 196, 255},
    {109, 224, 195, 255}, {37, 65, 70, 255}, {16, 22, 30, 255}
};
static const Palette light = {
    {238, 243, 242, 255}, {251, 253, 252, 255}, {231, 239, 238, 255},
    {193, 210, 208, 255}, {27, 45, 50, 255}, {75, 99, 104, 255},
    {0, 109, 91, 255}, {203, 232, 225, 255}, {251, 253, 252, 255}
};

typedef struct App {
    Workbench model;
    Glase_Renderer renderer;
    Clay_Vector2 scroll;
    bool clicked;
    bool failed;
    char count_label[32];
} App;

static const Palette *colors(const App *app)
{
    return app->model.light ? &light : &dark;
}

static void label(const char *value, int size, Clay_Color color, bool wrap)
{
    Clay_String string = {.length = (int32_t)strlen(value), .chars = value};
    CLAY_TEXT(string, CLAY_TEXT_CONFIG({
        .fontSize = (uint16_t)size,
        .textColor = color,
        .wrapMode = wrap ? CLAY_TEXT_WRAP_WORDS : CLAY_TEXT_WRAP_NONE
    }));
}

static void nav_button(Clay_ElementId id, const char *name, bool selected,
                       const Palette *p)
{
    Clay_Color fill = selected ? p->selected : p->panel;
    if (Clay_PointerOver(id) && !selected)
        fill = p->inset;
    CLAY({
        .id = id,
        .layout = {
            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(39)},
            .padding = {.left = 12, .right = 12},
            .childAlignment = {.y = CLAY_ALIGN_Y_CENTER},
            .childGap = 10
        },
        .backgroundColor = fill,
        .cornerRadius = CLAY_CORNER_RADIUS(7)
    }) {
        CLAY({
            .layout.sizing = {CLAY_SIZING_FIXED(6), CLAY_SIZING_FIXED(6)},
            .backgroundColor = selected ? p->accent : p->muted,
            .cornerRadius = CLAY_CORNER_RADIUS(3)
        }) {}
        label(name, 14, selected ? p->ink : p->muted, false);
    }
}

static void sidebar(const App *app, const Palette *p)
{
    CLAY({
        .layout = {
            .sizing = {CLAY_SIZING_FIXED(186), CLAY_SIZING_GROW(0)},
            .padding = CLAY_PADDING_ALL(16), .childGap = 8,
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = p->panel,
        .cornerRadius = CLAY_CORNER_RADIUS(12),
        .border = {.color = p->line, .width = CLAY_BORDER_OUTSIDE(1)}
    }) {
        label("WORKSPACE", 12, p->muted, false);
        nav_button(CLAY_ID("Files"), "Files", !app->model.settings, p);
        nav_button(CLAY_ID("Settings"), "Settings", app->model.settings, p);
        if (!app->model.settings) {
            CLAY({.layout.sizing.height = CLAY_SIZING_FIXED(12)}) {}
            label("LOCATIONS", 12, p->muted, false);
            for (int i = 0; i < WORKBENCH_FOLDER_COUNT; ++i)
                nav_button(CLAY_IDI("Folder", i), workbench_folder_name(i),
                           i == app->model.folder, p);
        }
    }
}

static void file_columns(const char *name, const char *type, const char *size,
                         int font_size, Clay_Color ink, Clay_Color muted)
{
    CLAY({.layout.sizing.width = CLAY_SIZING_GROW(0)}) {
        label(name, font_size, ink, false);
    }
    CLAY({.layout.sizing.width = CLAY_SIZING_FIXED(104)}) {
        label(type, font_size, muted, false);
    }
    CLAY({.layout.sizing.width = CLAY_SIZING_FIXED(55)}) {
        label(size, font_size, muted, false);
    }
}

static void file_list(const App *app, const Palette *p)
{
    CLAY({
        .layout = {
            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = p->panel,
        .cornerRadius = CLAY_CORNER_RADIUS(10),
        .border = {.color = p->line, .width = CLAY_BORDER_OUTSIDE(1)}
    }) {
        CLAY({
            .layout = {
                .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(38)},
                .padding = {.left = 14, .right = 14},
                .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}
            },
            .border = {.color = p->line, .width = {.bottom = 1}}
        }) {
            file_columns("Name", "Kind", "Size", 13, p->muted, p->muted);
        }
        CLAY({
            .id = CLAY_ID("FileScroll"),
            .layout = {
                .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                .padding = CLAY_PADDING_ALL(6), .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .clip = {.vertical = true, .childOffset = Clay_GetScrollOffset()}
        }) {
            int count = workbench_count(&app->model);
            for (int i = 0; i < count; ++i) {
                const Workbench_Entry *entry = workbench_entry(&app->model, i);
                Clay_ElementId id = CLAY_IDI("File", i);
                bool selected = i == app->model.selection;
                Clay_Color fill = selected ? p->selected :
                                  (Clay_PointerOver(id) ? p->inset : p->panel);
                CLAY({
                    .id = id,
                    .layout = {
                        .sizing = {CLAY_SIZING_GROW(0),
                                   CLAY_SIZING_FIXED(app->model.compact ? 32 : 46)},
                        .padding = {.left = 8, .right = 8},
                        .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}
                    },
                    .backgroundColor = fill,
                    .cornerRadius = CLAY_CORNER_RADIUS(6)
                }) {
                    file_columns(entry->name, entry->type, entry->size, 14,
                                 p->ink, p->muted);
                }
            }
        }
    }
}

static void file_details(const App *app, const Palette *p)
{
    const Workbench_Entry *entry = workbench_entry(&app->model, app->model.selection);
    CLAY({
        .id = CLAY_ID("Details"),
        .layout = {
            .sizing = {CLAY_SIZING_FIXED(198), CLAY_SIZING_GROW(0)},
            .padding = CLAY_PADDING_ALL(16), .childGap = 12,
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = p->panel,
        .cornerRadius = CLAY_CORNER_RADIUS(10),
        .border = {.color = p->line, .width = CLAY_BORDER_OUTSIDE(1)}
    }) {
        label("DETAILS", 12, p->muted, false);
        if (entry) {
            label(entry->name, 16, p->ink, true);
            label(entry->type, 12, p->accent, false);
            label(entry->size, 12, p->muted, false);
            label(entry->description, 13, p->muted, true);
        }
    }
}

static void settings_row(Clay_ElementId id, const char *name, const char *description,
                         bool value, const Palette *p)
{
    CLAY({
        .id = id,
        .layout = {
            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(68)},
            .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}, .childGap = 12,
            .padding = {.left = 16, .right = 16}
        },
        .backgroundColor = Clay_PointerOver(id) ? p->inset : p->panel,
        .cornerRadius = CLAY_CORNER_RADIUS(8),
        .border = {.color = p->line, .width = CLAY_BORDER_OUTSIDE(1)}
    }) {
        CLAY({
            .layout = {
                .sizing.width = CLAY_SIZING_GROW(0),
                .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 4
            }
        }) {
            label(name, 15, p->ink, false);
            label(description, 13, p->muted, true);
        }
        CLAY({
            .layout = {
                .sizing = {CLAY_SIZING_FIXED(44), CLAY_SIZING_FIXED(27)},
                .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}
            },
            .cornerRadius = CLAY_CORNER_RADIUS(13),
            .backgroundColor = value ? p->accent : p->inset
        }) {
            label(value ? "On" : "Off", 12, value ? p->accent_ink : p->muted, false);
        }
    }
}

static Clay_RenderCommandArray layout(App *app, Clay_Dimensions dimensions)
{
    const Palette *p = colors(app);
    snprintf(app->count_label, sizeof(app->count_label), "%d files",
             workbench_count(&app->model));
    Clay_SetLayoutDimensions(dimensions);
    Clay_BeginLayout();
    CLAY({
        .layout = {
            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
            .padding = CLAY_PADDING_ALL(20), .childGap = 17,
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = p->canvas
    }) {
        CLAY({
            .layout = {
                .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(44)},
                .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}, .childGap = 12
            }
        }) {
            CLAY({
                .layout.sizing = {CLAY_SIZING_FIXED(16), CLAY_SIZING_FIXED(16)},
                .backgroundColor = p->accent, .cornerRadius = CLAY_CORNER_RADIUS(5)
            }) {}
            label("Workbench", 26, p->ink, false);
        }
        CLAY({
            .layout = {
                .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = 17
            }
        }) {
            sidebar(app, p);
            CLAY({
                .layout = {
                    .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                    .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 12
                }
            }) {
                if (app->model.settings) {
                    label("Settings", 24, p->ink, false);
                    label("Appearance and file display", 14, p->muted, false);
                    settings_row(CLAY_ID("Theme"), "Light theme",
                                 "Use a light surface across both views.", app->model.light, p);
                    settings_row(CLAY_ID("Compact"), "Compact rows",
                                 "Fit more files into the list.", app->model.compact, p);
                    settings_row(CLAY_ID("Hidden"), "Show hidden files",
                                 "Include dotfiles in the project listing.", app->model.show_hidden, p);
                } else {
                    label(workbench_folder_name(app->model.folder), 24, p->ink, false);
                    label(app->count_label, 14, p->muted, false);
                    CLAY({
                        .layout = {
                            .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                            .childGap = 12
                        }
                    }) {
                        file_list(app, p);
                        file_details(app, p);
                    }
                }
            }
        }
        label(app->model.settings ? "Tab  Switch view" : "Tab  Switch view    Up / Down  Select file",
              12, p->muted, false);
    }
    return Clay_EndLayout();
}

static void activate(App *app)
{
    Workbench *model = &app->model;
    if (Clay_PointerOver(CLAY_ID("Files"))) {
        model->settings = false;
    } else if (Clay_PointerOver(CLAY_ID("Settings"))) {
        model->settings = true;
    } else if (model->settings) {
        if (Clay_PointerOver(CLAY_ID("Theme")))
            model->light = !model->light;
        else if (Clay_PointerOver(CLAY_ID("Compact")))
            model->compact = !model->compact;
        else if (Clay_PointerOver(CLAY_ID("Hidden")))
            workbench_toggle_hidden(model);
    } else {
        for (int i = 0; i < WORKBENCH_FOLDER_COUNT; ++i) {
            if (Clay_PointerOver(CLAY_IDI("Folder", i))) {
                workbench_open(model, i);
                return;
            }
        }
        for (int i = 0; i < workbench_count(model); ++i) {
            if (Clay_PointerOver(CLAY_IDI("File", i))) {
                model->selection = i;
                return;
            }
        }
    }
}

static void clay_error(Clay_ErrorData error)
{
    App *app = error.userData;
    app->failed = true;
    fprintf(stderr, "Clay: %.*s\n", (int)error.errorText.length, error.errorText.chars);
}

static void key_input(GLFWwindow *window, int key, int scan, int action, int mods)
{
    (void)scan;
    (void)mods;
    App *app = glfwGetWindowUserPointer(window);
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS)
        app->model.settings = !app->model.settings;
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (!app->model.settings && (action == GLFW_PRESS || action == GLFW_REPEAT)) {
        if (key == GLFW_KEY_UP)
            workbench_move(&app->model, -1);
        if (key == GLFW_KEY_DOWN)
            workbench_move(&app->model, 1);
    }
}

static void mouse_input(GLFWwindow *window, int button, int action, int mods)
{
    (void)mods;
    App *app = glfwGetWindowUserPointer(window);
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
        app->clicked = true;
}

static void scroll_input(GLFWwindow *window, double x, double y)
{
    App *app = glfwGetWindowUserPointer(window);
    app->scroll.x += (float)x;
    app->scroll.y += (float)y;
}

static bool click_element(App *app, Clay_ElementId id)
{
    Clay_ElementData element = Clay_GetElementData(id);
    if (!element.found)
        return false;
    Clay_BoundingBox box = element.boundingBox;
    Clay_SetPointerState((Clay_Vector2){box.x + box.width * 0.5f,
                                       box.y + box.height * 0.5f}, false);
    activate(app);
    return true;
}

static bool render(App *app, GLFWwindow *window, float delta, bool verify)
{
    int width, height, px_width, px_height;
    glfwGetWindowSize(window, &width, &height);
    glfwGetFramebufferSize(window, &px_width, &px_height);
    if (width <= 0 || height <= 0 || px_width <= 0 || px_height <= 0)
        return !verify;

    double x, y;
    glfwGetCursorPos(window, &x, &y);
    Clay_SetPointerState((Clay_Vector2){(float)x, (float)y},
                        glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
    Clay_UpdateScrollContainers(false, app->scroll, delta);
    app->scroll = (Clay_Vector2){0, 0};
    if (app->clicked) {
        activate(app);
        app->clicked = false;
    }

    Clay_Dimensions dimensions = {(float)width, (float)height};
    Clay_RenderCommandArray commands = layout(app, dimensions);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glase_draw(&app->renderer, commands, dimensions, px_width, px_height);
    if (verify) {
        unsigned char pixel[4];
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        Clay_Color expected = colors(app)->canvas;
        int text_commands = 0;
        for (int i = 0; i < commands.length; ++i)
            if (commands.internalArray[i].commandType == CLAY_RENDER_COMMAND_TYPE_TEXT)
                ++text_commands;
        if (abs(pixel[0] - (int)expected.r) > 1 || abs(pixel[1] - (int)expected.g) > 1 ||
            abs(pixel[2] - (int)expected.b) > 1 || text_commands < 10 ||
            glGetError() != GL_NO_ERROR)
            return false;
    }
    glfwSwapBuffers(window);
    return !app->failed;
}

static bool check_examples(App *app, GLFWwindow *window)
{
    Workbench invalid = app->model;
    const int invalid_folders[] = {-1, WORKBENCH_FOLDER_COUNT};
    for (int i = 0; i < 2; ++i) {
        invalid.folder = invalid_folders[i];
        if (workbench_folder_name(invalid.folder)[0] ||
            workbench_entry(&invalid, 0) || workbench_count(&invalid))
            return false;
    }

    if (!render(app, window, 0, true) ||
        !click_element(app, CLAY_IDI("Folder", 1)) || app->model.folder != 1 ||
        !render(app, window, 0, true) ||
        !click_element(app, CLAY_IDI("File", 1)) || app->model.selection != 1 ||
        !click_element(app, CLAY_ID("Settings")) || !app->model.settings ||
        !render(app, window, 0, true))
        return false;

    if (!click_element(app, CLAY_ID("Compact")) || !app->model.compact ||
        !click_element(app, CLAY_ID("Hidden")) || !app->model.show_hidden ||
        !click_element(app, CLAY_ID("Theme")) || !app->model.light ||
        !render(app, window, 0, true) ||
        !click_element(app, CLAY_ID("Files")) || app->model.settings ||
        !render(app, window, 0, true) ||
        !click_element(app, CLAY_IDI("Folder", 0)) || app->model.folder != 0 ||
        !render(app, window, 0, true))
        return false;

    Clay_ElementData row = Clay_GetElementData(CLAY_IDI("File", 0));
    if (!row.found || row.boundingBox.height != 32 || workbench_count(&app->model) != 6)
        return false;

    glfwSetWindowSize(window, 880, 520);
    double deadline = glfwGetTime() + 2.0;
    while (glfwGetTime() < deadline) {
        int width, height;
        glfwPollEvents();
        glfwGetWindowSize(window, &width, &height);
        if (width == 880 && height == 520)
            return render(app, window, 0, true);
        glfwWaitEventsTimeout(0.01);
    }
    return false;
}

int main(int argc, char **argv)
{
    bool check = argc == 2 && strcmp(argv[1], "--check") == 0;
    if (!(argc == 1 || check)) {
        fprintf(stderr, "Usage: %s [--check]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!glfwInit()) {
        fprintf(stderr, "Could not initialize GLFW.\n");
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    GLFWwindow *window = glfwCreateWindow(1080, 680, "GLASE GUI tests - Workbench", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;
    App app = {0};
    void *arena = NULL;
    glfwSetWindowSizeLimits(window, 880, 520, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress)) {
        fprintf(stderr, "Could not load OpenGL with GLAD.\n");
        goto cleanup;
    }
    glfwSwapInterval(check ? 0 : 1);
    char error[512] = {0};
    if (!glase_init(&app.renderer, error, sizeof(error))) {
        fprintf(stderr, "GLASE initialization failed: %s\n", error);
        goto cleanup;
    }
    uint32_t capacity = Clay_MinMemorySize();
    arena = malloc(capacity);
    if (!arena)
        goto cleanup;
    Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(capacity, arena),
                    (Clay_Dimensions){1080, 680},
                    (Clay_ErrorHandler){.errorHandlerFunction = clay_error, .userData = &app});
    if (!glase_use_system_font(&app.renderer, error, sizeof(error))) {
        fprintf(stderr, "Could not load the Workbench system font: %s\n", error);
        goto cleanup;
    }
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, key_input);
    glfwSetMouseButtonCallback(window, mouse_input);
    glfwSetScrollCallback(window, scroll_input);

    if (check) {
        glfwPollEvents();
        if (!check_examples(&app, window)) {
            fprintf(stderr, "Workbench GUI checks failed.\n");
            goto cleanup;
        }
        puts("File navigation, selection, settings, and rendering checks passed.");
    } else {
        double previous = glfwGetTime();
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            double now = glfwGetTime();
            if (!render(&app, window, (float)(now - previous), false))
                goto cleanup;
            previous = now;
        }
    }
    result = EXIT_SUCCESS;

cleanup:
    glase_destroy(&app.renderer);
    Clay_SetCurrentContext(NULL);
    free(arena);
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
