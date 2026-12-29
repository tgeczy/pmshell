/********************************************************************

   wfshow.h

   "Show in folder" of browsers and other programs: a folder is opened,
   and in it the file they mean is selected.

   Such a program calls SHOpenFolderAndSelectItems. That has the folder
   opened, by us if we open the folders, and then looks for the new window
   in the list Windows keeps of its folder windows. Up to version 0.5.3 it
   found none, waited for 20 seconds, and nothing was selected. So we stand
   in that list while the folder opens, and are told what to select.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* "winfile.exe /select PATH" opens the folder of the file, with the file selected. */
#define SELECT_SWITCH   L"/select"

/* The folder is about to open: whoever has asked for it may say which files they mean. */
VOID ShowBegin(LPCWSTR pszFolder);

/* The same for "/select". Cuts the name off the path, and leaves the folder. */
VOID ShowBeginFile(LPWSTR pszPath);

/* File Manager closes. */
VOID ShowEnd(VOID);

/*
 * Selects in a list that has just been filled what was asked for, brings it
 * into view, and has the keyboard there. FALSE if nothing was asked for, or
 * the folder does not show it.
 */
BOOL ShowSelect(HWND hwndLB, LPXDTALINK lpStart);

/* TRUE if this message of the main window was about what is to be selected; it has been done then. */
BOOL ShowOnMessage(UINT uMsg);
