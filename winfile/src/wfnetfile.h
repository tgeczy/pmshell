/********************************************************************

   wfnetfile.h

   The dialogs of Windows that ask for files on this PC.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Where to save; pszPath comes with a name for it. 0, or an error; ERROR_CANCELLED if the user wants none. */
DWORD NetFileAskWhere(HWND hwnd, LPWSTR pszPath, DWORD cchPath);

/* In which folder of this PC the folder pszName is to be. pszPath has MAX_PATH. */
DWORD NetFileAskFolder(HWND hwnd, LPCWSTR pszName, LPWSTR pszPath);

/* Which files, one or several. The answer is one path, or a folder and then the names in it, each with a zero at its end
   and one more at the end of all. */
DWORD NetFileAskWhich(HWND hwnd, LPWSTR pszPaths, DWORD cchPaths);
