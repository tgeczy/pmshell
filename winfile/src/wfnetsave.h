/********************************************************************

   wfnetsave.h

   Saves a file of a web or FTP server on this PC: asks where to, and
   shows how far it is.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetprogress.h"

/* Saves a file, or with a slash at the end of its address a whole folder. In pszFolder; with NULL the user is asked where. Returns when the file is there. 0, or an error for
   NetWebError or of Windows; ERROR_CANCELLED if the user stopped it. */
DWORD NetSave(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName, LPCWSTR pszFolder);

/* Of NetWebError: this many things of a folder could not be saved. */
#define NETERROR_LEFT       0x20100000

/* Only asks, and the saving is for wfnetprogress.h. 0 or an error, as above. */
DWORD NetSaveNew(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName, LPCWSTR pszFolder, NETPROGRESS **ppWork);
LPCWSTR NetSavePath(const NETPROGRESS *pWork);
