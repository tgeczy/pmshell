/*
 * PASTEITEMS.H
 *   "Paste as Program Items": files copied in File Manager or Explorer
 *   become items of the group, and so do files dragged onto it. The files
 *   themselves stay where they are and as they are.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Into the current group. */
void PasteItems_Paste(HWND hwndOwner);

/* Files have been let go over a group: WM_DROPFILES. */
void PasteItems_Drop(HWND hwndOwner, PMGROUP *pg, HDROP hDrop);

/* The names of the files, each ending in a zero and another one at the end. Free it with Mem_Free; NULL if there are none. */
WCHAR *PasteItems_ReadDrop(HDROP hDrop);

/* The same of what has been copied. For g_sysint. */
WCHAR *PasteItems_ReadClipboard(HWND hwnd);
