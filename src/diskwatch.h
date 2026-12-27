/*
 * DISKWATCH.H
 *   Waits, on a thread of its own, for something in a few folders to
 *   change, and tells the frame once it has been quiet for a moment.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* For the frame: something in the folders has changed. */
#define WM_DISKCHANGED  (WM_APP + 8)

#define DISKWATCH_MAX   4       /* folders */

/* The first cDeep of the folders with all that is below them. Those that are "" or not there are left out. */
BOOL DiskWatch_Start(const WCHAR *const *ppszFolders, UINT cFolders, UINT cDeep);

void DiskWatch_Stop(void);
