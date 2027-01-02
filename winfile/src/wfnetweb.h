/********************************************************************

   wfnetweb.h

   Folders on a web or FTP server. Of a web server it gets the "Index of"
   page, or the list of WebDAV if there is none; for FTP see wfnetftp.h. If the server wants a name and a password,
   they are asked for.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetindex.h"
#include "wfnetwho.h"
#include "../../src/update/http.h"

typedef struct {
   DWORD dwError;                /* for NetWebError; ERROR_CANCELLED: the user did not want to say who they are */
   WCHAR szUrl[NETPATH_CCH];     /* the server may have sent us on */
   INT cEntries;
   NETENTRY *pEntries;
} NETPAGE;

BOOL NetWebIs(LPCWSTR pszPath);  /* "http://...", "https://...", "ftp://..." or a device, see wfnetdevice.h */

/* Returns at once and asks in a thread. Then uMsg is posted to hwnd with nJob in wParam and in lParam a NETPAGE, for
   NetWebFree. The question for name and password is that of Windows, in front of hwnd, which can keep them. */
BOOL NetWebList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl);
VOID NetWebFree(NETPAGE *pPage);

/* The same for a thread that can wait. szUrl is filled in, the rest is zero; pEntries is for LocalFree. */
VOID NetWebRead(const NETWAITER *pWaiter, NETPAGE *pPage);

/* The server does not give this one thing out. It may well give the next. */
BOOL NetWebIsRefused(DWORD dwError);

/* Nobody waits for the page any more: no question is asked for it. */
VOID NetWebForget(VOID);

/* A file, for a thread that can wait. Returns 0 or an error. */
DWORD NetWebGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink);

/* Any question, for a thread that can wait. pszUrl, of NETPATH_CCH, gets where the answer came from. Who asks is told to
   the server if it wants that. Returns 0, an error, 201 to 299 if the server says so, or NETWEB_STATUS and what it says. */
#define NETWEB_STATUS       0x20000000
DWORD NetWebAsk(const NETWAITER *pWaiter, LPWSTR pszUrl, HTTPGET *pGet);

/* What went wrong, in words. FALSE if it has nothing to do with these servers. */
BOOL NetWebError(DWORD dwError, LPWSTR pszText, INT cch);

/* Neither a player nor a browser gets this file: they cannot do FTP, and do not know the password we have given. */
BOOL NetWebOnlySaves(LPCWSTR pszUrl);

/* Songs and films go to their player, which plays them from the web. All else goes to the browser. Not
   for FTP: neither of them can do that any more. */
BOOL NetWebOpen(HWND hwnd, LPCWSTR pszUrl);

/* Only in the browser, whatever the address ends with. */
BOOL NetWebOpenPage(HWND hwnd, LPCWSTR pszUrl);

/* Music or a film, by the ending of its name or address. */
BOOL NetWebIsPlayed(LPCWSTR pszUrl);
