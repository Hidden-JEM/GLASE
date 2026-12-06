/*
 * Copyright (c) 2026 James E. Mick
 * Licensed under the MIT License. See LICENSE in the project root.
 */
#ifndef GLASE_GUI_MODEL_H
#define GLASE_GUI_MODEL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { WORKBENCH_FOLDER_COUNT = 3 };

typedef struct Workbench_Entry {
    const char *name;
    const char *type;
    const char *size;
    const char *description;
    bool hidden;
} Workbench_Entry;

typedef struct Workbench {
    int folder;
    int selection;
    bool settings;
    bool compact;
    bool show_hidden;
    bool light;
} Workbench;

const char *workbench_folder_name(int folder);
const Workbench_Entry *workbench_entry(const Workbench *model, int visible_index);
int workbench_count(const Workbench *model);
void workbench_open(Workbench *model, int folder);
void workbench_move(Workbench *model, int direction);
void workbench_toggle_hidden(Workbench *model);

#ifdef __cplusplus
}
#endif
#endif
