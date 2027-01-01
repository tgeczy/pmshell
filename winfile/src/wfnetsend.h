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

#include "wfnetprogress.h"

/* Whether the folder on the server has something with this name already. */
typedef enum { NETTHERE_NOTHING, NETTHERE_FILE, NETTHERE_FOLDER } NETTHERE;
typedef NETTHERE (*NETISTHERE)(LPCWSTR pszName);

/* An upload, for wfnetprogress.h. pszPaths are the files and folders, each with a zero at its end and one
   more at the end of all; with NULL the user is asked.
   Asks all there is to ask before. 0 or an error, ERROR_CANCELLED if the user has thought better of it. The work ends
   with 0, or an error for NetWebError or of Windows. */
DWORD NetSendNew(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszPaths, NETISTHERE pfnIsThere, NETPROGRESS **ppWork);

/* What to call it: "Songs", or "Songs and 2 more". */
VOID NetSendName(const NETPROGRESS *pWork, LPWSTR psz, INT cch);

/* When it has ended: pszLast, of NETPATH_CCH, gets the address of the last one that is there, or nothing, and pszName,
   of NETTITLE_CCH, the name of the one it ended with. */
VOID NetSendResult(const NETPROGRESS *pWork, LPWSTR pszLast, LPWSTR pszName);
