/********************************************************************

   wfnetsend.h

   Uploads files and folders of this PC to an FTP or WebDAV server: asks
   which ones, and shows how far it is.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Whether the folder on the server has something with this name already. */
typedef enum { NETTHERE_NOTHING, NETTHERE_FILE, NETTHERE_FOLDER } NETTHERE;
typedef NETTHERE (*NETISTHERE)(LPCWSTR pszName);

/* pszPaths are the files and folders, each with a zero at its end and one more at the end of all; with NULL the user is asked.
   Returns when the files are there. 0, or an error for NetWebError or of Windows; ERROR_CANCELLED if the user stops it.
   pszLast, of NETPATH_CCH, gets the address of the last one that is there, or nothing, and pszName, of NETTITLE_CCH, the
   name of the one it ended with. */
DWORD NetSend(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszPaths, NETISTHERE pfnIsThere, LPWSTR pszLast, LPWSTR pszName);
