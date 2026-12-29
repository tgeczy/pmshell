/*
 * FOLDERLIST.H
 *   Windows 7 and older, with PMShell in place of Explorer: the list of
 *   folder windows, which Explorer keeps there and nobody else.
 *
 *   "Show in folder" of a browser looks for the window in it. Without the
 *   list that failed at once, and nothing happened. Ours has a window for
 *   every folder: a stand-in, see standin.h, and what is to be selected
 *   opens in File Manager or in Explorer, as chosen on F3.
 *
 *   From Windows 10 on Windows keeps the list itself, and File Manager
 *   puts its windows there; see winfile/src/wfshow.h. Reached through
 *   g_sysint only.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <exdisp.h>

/* Keeps the list from now on, or no longer. pfnShow is given the full path of a file, soon after it was asked for. */
void FolderList_Keep(BOOL fKeep, void (*pfnShow)(const WCHAR *pszPath));

BOOL FolderList_IsKept(void);

/* The window of Explorer's that last came on our list, once and from any thread; NULL if it is not this one. */
IWebBrowserApp *FolderList_Take(HWND hwnd);
