/********************************************************************

   wfopenwith.h

   "Open With" for the selected files: a submenu with the programs that
   Windows knows for this kind of file, and "Choose an App..." below them.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Puts the submenu into a menu, above Move. */
VOID OpenWithInsert(HMENU hmenu, LPCWSTR pszText);

/*
 * To be called for every menu that opens. TRUE if it was this submenu: it
 * has now what fits to the files that are selected.
 */
BOOL OpenWithFill(HMENU hmenu, HWND hwnd);

/*
 * TRUE if an entry with this text, in the menu that Windows has for the
 * files, is its own "Open With...": in Windows 2000 nothing else tells.
 */
BOOL OpenWithIsNamed(LPCWSTR pszText, HWND hwnd);

/* TRUE if the command came from the submenu; the files have been opened then. */
BOOL OpenWithRun(UINT id, HWND hwnd);
