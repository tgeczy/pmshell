/********************************************************************

   wfsort.h

   The order in which each folder is sorted, kept from one time to the
   next, as Explorer does.

   No name of a folder is written down. A folder has a number on its
   drive, given by Windows, and that is what winfile.ini has:

      [FolderSort]
      1A2B3C4D-0005000000012F3A=3

   The number stays when the folder is renamed or moved on its drive. A
   folder sorted by name, as all are at first, is not listed at all.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* The user has sorted the folder of this window: dwSort is IDD_NAME and on. */
VOID SortRemember(HWND hwndChild, DWORD dwSort);

/*
 * The window is about to show pszPath, "C:\\Users\\*.*": takes the order
 * of that folder. When the folder it shows is only read again, the order
 * is left alone. Call it before the title of the window is set.
 */
VOID SortForFolder(HWND hwndChild, LPCWSTR pszPath, BOOL bNew);
