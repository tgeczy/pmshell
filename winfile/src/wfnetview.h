/********************************************************************

   wfnetview.h

   Opens a file of a server with a program of this PC, for which it needs a
   copy here. The copies are in a folder of their own among the temporary
   files, and go after some days.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

typedef enum { VIEW_NOT, VIEW_OPEN, VIEW_ASKWITH } NETVIEW;

/* A new empty folder for one of them. pszFolder has MAX_PATH. 0 or an error. */
DWORD NetViewFolder(LPWSTR pszFolder);

/* With the program that Windows has for it, or the one the user chooses. */
VOID NetViewOpen(HWND hwnd, LPCWSTR pszPath, NETVIEW nHow);
