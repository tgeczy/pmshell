/********************************************************************

   wfonce.h

   One window for one place: a File Manager that is to open where another
   one is already has that one come to the front, and does not start.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* What is to open. */
#define ONCE_PLACE      L'P'    /* a folder */
#define ONCE_FOLDER     L'F'    /* a folder that Windows asks for: see ShowBegin */
#define ONCE_SELECT     L'S'    /* a file in its folder */
#define ONCE_DRIVES     L'D'    /* the drives; without a path */
#define ONCE_LAST       L'L'    /* the folder of last time; without a path */

/* TRUE if a File Manager that is open has gone there. Ask before there is a window. */
BOOL OnceGoTo(WCHAR chWhat, LPCWSTR pszPath);

/* This one has begun at the drives, or where it was last time. Until another folder is opened in it, that is where it is. */
VOID OnceBegan(WCHAR chWhat);

/* TRUE if this message of the main window was another one asking; *plResult is the answer. */
BOOL OnceOnMessage(UINT uMsg, LPARAM lParam, LRESULT *plResult);

/* On WM_SETFOCUS of the main window: TRUE if the keyboard has gone to the drives. */
BOOL OnceTakeFocus(VOID);
