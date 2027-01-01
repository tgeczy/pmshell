/********************************************************************

   wfnetdavput.h

   Puts files and folders on a web server that knows WebDAV, as Nextcloud
   and the boxes at home do. For the lists of such a server see wfnetdav.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetweb.h"

#define NETERROR_NOTDAV     0x20070000       /* it only gives files out */

typedef struct {
   const NETWAITER *pWaiter;
   DWORD dwScheme;                           /* see http.h */
   WCHAR szFolder[NETPATH_CCH];
} NETDAVPUT;

/* As those of wfnetftp.h: names are "Songs/One/a.mp3", and the folders in them have to be there. All of them are for a
   thread that can wait, and return 0 or an error for NetWebError. Nothing has to be closed in the end. */
DWORD NetDavBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETDAVPUT *pPut);
DWORD NetDavFolder(NETDAVPUT *pPut, LPCWSTR pszName);
DWORD NetDavFile(NETDAVPUT *pPut, LPCWSTR pszName, BOOL bReplace, ULONGLONG cb, HTTPSOURCE pfnSource, VOID *pvSource);
