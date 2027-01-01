/********************************************************************

   wfnetclip.h

   Copy and paste between the Network window and File Manager. A file
   on a server is copied as its address, and comes when it is pasted.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* An address, for every program as text. With a name it is a file or folder on a server, which File Manager can paste. */
BOOL NetClipCopy(HWND hwnd, LPCWSTR pszAddress, LPCWSTR pszName);

/* TRUE if a file or folder on a server has been copied. */
BOOL NetClipIs(VOID);

/* Which one; the same buffers as above, of NETPATH_CCH and NETTITLE_CCH. */
BOOL NetClipGet(HWND hwnd, LPWSTR pszAddress, LPWSTR pszName);

/* Gets it into this folder, and tells if that cannot be done. */
VOID NetClipPaste(HWND hwnd, LPCWSTR pszFolder);

/* The files of this PC that have been copied: their paths, each with a zero at its end and one more at the end of all.
   For LocalFree; NULL if there are none. */
LPWSTR NetClipFiles(HWND hwnd);

/* The other way round: such paths, for every program that takes files. */
BOOL NetClipCopyFiles(HWND hwnd, LPCWSTR pszPaths);
