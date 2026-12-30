/********************************************************************

   wfnetsend.h

   Uploads files of this PC to an FTP server: asks which ones, and shows
   how far it is.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if the folder has a file with this name already. */
typedef BOOL (*NETISTHERE)(LPCWSTR pszName);

/* Returns when the files are there. 0, or an error for NetWebError or of Windows; ERROR_CANCELLED if the user stopped it.
   pszLast, of NETPATH_CCH, gets the address of the last one that is there, or nothing, and pszName, of NETTITLE_CCH, the
   name of the one it ended with. */
DWORD NetSend(HWND hwnd, LPCWSTR pszFolder, NETISTHERE pfnIsThere, LPWSTR pszLast, LPWSTR pszName);
