/********************************************************************

   wfnetftp.h

   Folders and files on an FTP server. Every server is asked for
   encryption (FTP over TLS) first, which the FTP client of Windows cannot
   do, so this is one of our own.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetindex.h"
#include "wfnetwho.h"
#include "../../src/update/http.h"

BOOL NetFtpIs(LPCWSTR pszPath);        /* "ftp://..." or "ftps://..." */
BOOL NetFtpIsSecure(LPCWSTR pszPath);  /* only the second one: never without encryption */

/* Both wait for the server, so they are for a thread. They go in as "anonymous", and ask for a name if that is refused,
   or if the address has a name in it. They return 0 or an error, for NetFtpError if it is of the server.

   The list is to be LocalFree'd. pszUrl gets its slash at the end. If it is the address of a file, that is the only
   line: some servers show no list, but give out a file to those who know its address. */
DWORD NetFtpList(const NETWAITER *pWaiter, LPWSTR pszUrl, NETENTRY **ppEntries, INT *pc);
DWORD NetFtpGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink);

/* Gives a file piece by piece: 0 with *pcb at 0 is its end, and anything but 0 ends it with that as the error. */
typedef DWORD (WINAPI *NETSOURCE)(VOID *pv, BYTE *pb, DWORD cbMax, DWORD *pcb);

/* Puts a file into a folder. pszUrl, of NETPATH_CCH, gets its address, as the list has it. If it fails half way, what is
   there of the file is deleted. If there is one with this name, bReplace has to be TRUE, or it is ERROR_FILE_EXISTS; that
   one stays until the new one is there as a whole. */
DWORD NetFtpPut(const NETWAITER *pWaiter, LPCWSTR pszFolder, LPCWSTR pszName, BOOL bReplace, NETSOURCE pfnSource,
   VOID *pvSource, LPWSTR pszUrl);

BOOL NetFtpError(DWORD dwError, LPWSTR pszText, INT cch);
