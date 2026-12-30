/********************************************************************

   wfnetshare.h

   The shared folders of a computer, and getting into them. Most at home
   have no password: nobody is asked for one until the computer says no.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETPATH_CCH     1000
#define NETSHARE_CCH    84
#define NETREMARK_CCH   128

typedef struct {
   WCHAR szName[NETSHARE_CCH];
   WCHAR szRemark[NETREMARK_CCH];
} NETSHARE;

typedef struct {
   DWORD dwError;                /* ERROR_CANCELLED: the user did not want to say who they are */
   INT cShares;
   NETSHARE aShares[1];
} NETANSWER;

/* The part of Windows that knows shared folders, for lpProvider. Without it Windows asks every kind of network in turn,
   and that took 21 seconds. Empty if it is not known. */
VOID NetShareProvider(LPWSTR pszProvider, DWORD cch);

/* Both return at once and ask in a thread. Then uMsg is posted to hwnd with nJob in wParam, and in lParam a NETANSWER
   that is the window's to LocalFree. If a name and password are needed, Windows asks for them in front of hwnd. */
BOOL NetShareList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszServer);     /* "\\server" */
BOOL NetShareEnter(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszPath);      /* "\\server\share\folder" */
