/********************************************************************

   wfnetftp.h

   Folders and files on an FTP server, with the FTP client of Windows,
   which is loaded when it is needed.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetindex.h"
#include "wfnetwho.h"
#include "../../src/update/http.h"

BOOL NetFtpIs(LPCWSTR pszPath);     /* "ftp://..." */

/* Both wait for the server, so they are for a thread. They go in as "anonymous", and ask for a name if that is refused,
   or if the address has a name in it. They return 0 or an error, for NetFtpError if it is of the server.

   The list is to be LocalFree'd. pszUrl gets its slash at the end. If it is the address of a file, that is the only
   line: some servers show no list, but give out a file to those who know its address. */
DWORD NetFtpList(const NETWAITER *pWaiter, LPWSTR pszUrl, NETENTRY **ppEntries, INT *pc);
DWORD NetFtpGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink);

BOOL NetFtpError(DWORD dwError, LPWSTR pszText, INT cch);
