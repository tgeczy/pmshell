/********************************************************************

   wfnetwho.h

   Who we are on a server that wants to know: asks for a name and a
   password, with the question of Windows, which can keep them.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETORIGIN_CCH   300

/* Somebody who waits for an answer of the network. When *pnNow is no longer nJob, they have stopped waiting. */
typedef struct {
   HWND hwnd;                    /* questions come up in front of it */
   volatile LONG *pnNow;
   LONG nJob;
} NETWAITER;

#define NetWaits(pWaiter)  (*(pWaiter)->pnNow == (pWaiter)->nJob)

/* "https://host:port" of an address, or "ftp://name@host". pszOrigin has NETORIGIN_CCH. */
VOID NetWhoOrigin(LPCWSTR pszUrl, LPWSTR pszOrigin);

/* The name and password that were given for this server. FALSE if there are none. */
BOOL NetWhoKnown(LPCWSTR pszOrigin, LPCWSTR *ppszUser, LPCWSTR *ppszPassword);

/* Asks, or takes what Windows has kept. After that they are known. bAgain: the last ones were wrong. bSecure: they
   are sent encrypted; the question says so if not. Returns an error of Windows: ERROR_CANCELLED, or
   ERROR_CALL_NOT_IMPLEMENTED where Windows has no such question. */
DWORD NetWhoAsk(HWND hwnd, LPCWSTR pszOrigin, BOOL bAgain, BOOL bSecure);

/* Whether the server took them. Only then does Windows keep them, if the user wanted that. */
VOID NetWhoConfirm(LPCWSTR pszOrigin, BOOL bRight);
