/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#include "model.h"

namespace {

const Workbench_Entry project[] = {
    {"api-guide.md", "Markdown", "14 KB", "Renderer setup, drawing, and host integration.", false},
    {"glase.h", "C header", "31 KB", "Header-only renderer for Clay command lists.", false},
    {"workbench.c", "C source", "18 KB", "Clay layouts and GLFW input handling.", false},
    {"model.cpp", "C++ source", "3 KB", "C++11 state exposed through a C interface.", false},
    {"CMakeLists.txt", "Build file", "2 KB", "Standalone desktop GUI test build.", false},
    {".workspace", "Settings", "1 KB", "Example hidden workspace settings.", true}
};

const Workbench_Entry assets[] = {
    {"brand-mark.png", "Image", "24 KB", "Sample artwork entry.", false},
    {"palette.txt", "Text", "1 KB", "Sample color values for the workbench.", false},
    {"type-specimen.txt", "Text", "2 KB", "Sample reference for the UI type scale.", false}
};

const Workbench_Entry build[] = {
    {"glase_gui_tests", "Executable", "312 KB", "Example test executable listing.", false},
    {"compile_commands.json", "JSON", "19 KB", "Sample compiler command database.", false},
    {"render-check.log", "Log", "2 KB", "Example rendering verification output.", false}
};

struct Folder {
    const char *name;
    const Workbench_Entry *entries;
    int count;
};

template <unsigned N>
Folder folder(const char *name, const Workbench_Entry (&entries)[N])
{
    return Folder{name, entries, static_cast<int>(N)};
}

const Folder folders[] = {
    folder("Project", project), folder("Assets", assets), folder("Build", build)
};

} // namespace

const char *workbench_folder_name(int index)
{
    if (index < 0 || index >= WORKBENCH_FOLDER_COUNT)
        return "";
    return folders[index].name;
}

const Workbench_Entry *workbench_entry(const Workbench *model, int visible_index)
{
    if (model->folder < 0 || model->folder >= WORKBENCH_FOLDER_COUNT)
        return nullptr;
    const Folder &current = folders[model->folder];
    for (int i = 0; i < current.count; ++i) {
        const Workbench_Entry &entry = current.entries[i];
        if ((!entry.hidden || model->show_hidden) && visible_index-- == 0)
            return &entry;
    }
    return nullptr;
}

int workbench_count(const Workbench *model)
{
    if (model->folder < 0 || model->folder >= WORKBENCH_FOLDER_COUNT)
        return 0;
    const Folder &current = folders[model->folder];
    int visible = 0;
    for (int i = 0; i < current.count; ++i)
        if (!current.entries[i].hidden || model->show_hidden)
            ++visible;
    return visible;
}

void workbench_open(Workbench *model, int index)
{
    if (index >= 0 && index < WORKBENCH_FOLDER_COUNT) {
        model->folder = index;
        model->selection = 0;
    }
}

void workbench_move(Workbench *model, int direction)
{
    int next = model->selection + direction;
    if (next >= 0 && next < workbench_count(model))
        model->selection = next;
}

void workbench_toggle_hidden(Workbench *model)
{
    model->show_hidden = !model->show_hidden;
    if (model->selection >= workbench_count(model))
        model->selection = workbench_count(model) - 1;
}
