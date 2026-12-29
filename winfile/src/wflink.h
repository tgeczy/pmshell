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

/* TRUE if the file is a shortcut to a folder that is there.  pszOut has room for MAXPATHLEN. */
BOOL LinkGetFolder(LPCWSTR pszFile, LPWSTR pszOut);
