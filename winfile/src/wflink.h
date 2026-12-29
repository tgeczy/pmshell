/********************************************************************

   wflink.h

   Shortcuts to folders.  Windows gives them to whatever stands first in its
   menu for folders, which may be the command of another program.  Here they
   are opened as the folder itself.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if the file was a shortcut to a folder, which is open now.  FALSE for all else: it is to be opened as ever. */
BOOL LinkOpenFolder(LPCWSTR pszFile, BOOL bReplaceOpen, HWND hwndActive);
