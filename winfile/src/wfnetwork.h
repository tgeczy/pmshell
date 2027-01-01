/********************************************************************

   wfnetwork.h

   The Network window: the computers of your own network, the places you
   have added, and the shared folders in them. It is a File Manager of
   its own, "winfile.exe /network", so that a computer which does not
   answer holds up nothing else.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETWORK_SWITCH  L"/network"
#define NETWORK_CLASS   L"WFS_Network"

/* From File Manager: opens the window, or brings the one there is to the front. */
VOID NetworkOpen(HWND hwnd);

/* The window itself; returns when it is closed. */
VOID NetworkRun(VOID);

/* What could not be done, ids with a name in it, and why. Nothing for ERROR_CANCELLED. */
VOID NetworkShowError(HWND hwnd, UINT ids, DWORD dwError, LPCWSTR pszName);

/* The same as text, with pszBetween between the two. */
VOID NetworkErrorText(UINT ids, DWORD dwError, LPCWSTR pszName, LPCWSTR pszBetween, LPWSTR pszText, INT cch);

/* A file of this PC, in its folder in File Manager. */
VOID NetworkShowFile(HWND hwnd, LPCWSTR pszPath);
