/********************************************************************

   wfnetweb.h

   Folders on a web server: gets the "Index of" page of one, asks for a name
   and a password if the server wants them, and opens the files.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetindex.h"

typedef struct {
   DWORD dwError;                /* for NetWebError; ERROR_CANCELLED: the user did not want to say who they are */
   WCHAR szUrl[NETPATH_CCH];     /* the server may have sent us on */
   INT cEntries;
   NETENTRY *pEntries;
} NETPAGE;

BOOL NetWebIs(LPCWSTR pszPath);  /* "http://..." or "https://..." */

/* Returns at once and asks in a thread. Then uMsg is posted to hwnd with nJob in wParam and in lParam a NETPAGE, for
   NetWebFree. The question for name and password is that of Windows, in front of hwnd, which can keep them. */
BOOL NetWebList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl);
VOID NetWebFree(NETPAGE *pPage);

/* Nobody waits for the page any more: no question is asked for it. */
VOID NetWebForget(VOID);

/* What went wrong, in words. FALSE if it has nothing to do with the web. */
BOOL NetWebError(DWORD dwError, LPWSTR pszText, INT cch);

/* Songs and films go to their player, which plays them from the web. All else goes to the browser. */
BOOL NetWebOpen(HWND hwnd, LPCWSTR pszUrl);
