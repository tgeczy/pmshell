/********************************************************************

   wfback.h

   The folders a window was in before, each window for itself: so back
   never leads to where another window was.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* The window shows this folder now; the path ends in what is shown of it, such as "*.*". */
VOID BackNote(HWND hwnd, LPCWSTR pszSpec);

/* Goes one step back or forward in the current window. With nowhere to go it beeps. */
VOID BackGo(HWND hwnd, BOOL bForward);
