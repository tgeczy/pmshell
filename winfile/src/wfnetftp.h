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

/* Puts files into a folder, or gets them, one after the other and on one line. Names are as "Songs/One/a.mp3", and the folders in them
   have to be there. */
typedef struct NETFTPPUT NETFTPPUT;

DWORD NetFtpBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETFTPPUT **ppPut);
VOID NetFtpEnd(NETFTPPUT *pPut);

/* A folder that is there already is no error. */
DWORD NetFtpFolder(NETFTPPUT *pPut, LPCWSTR pszName);

/* If it fails half way, what is there of the file is deleted. If there is one with this name, bReplace has to be TRUE,
   or it is ERROR_FILE_EXISTS. That one stays until the new one is there as a whole. */
DWORD NetFtpFile(NETFTPPUT *pPut, LPCWSTR pszName, BOOL bReplace, HTTPSOURCE pfnSource, VOID *pvSource);

/* The other way. pszUrl is the address of a folder, with its slash, or of a file below the one it began with. */
DWORD NetFtpListNext(NETFTPPUT *pPut, LPCWSTR pszUrl, NETENTRY **ppEntries, INT *pc);
DWORD NetFtpGetNext(NETFTPPUT *pPut, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink);

/* The server does not give this one thing out, and the line is as good as before. */
BOOL NetFtpIsRefused(DWORD dwError);

/* Of WebDAV too. */
#define NETERROR_NOTTAKEN   0x20040000
#define NETERROR_NOROOM     0x20050000
BOOL NetFtpError(DWORD dwError, LPWSTR pszText, INT cch);
