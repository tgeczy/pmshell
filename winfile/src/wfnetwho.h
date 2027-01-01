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
#include <wincred.h>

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

typedef struct {
   WCHAR szUser[CREDUI_MAX_USERNAME_LENGTH + 1];
   WCHAR szPassword[CREDUI_MAX_PASSWORD_LENGTH + 1];
} NETWHO;

/*
 * The name and password that were given for this server. FALSE if there are none. The caller has a copy of its own,
 * to be wiped after use: while one server takes its time, the user may sign in to another.
 */
BOOL NetWhoKnown(LPCWSTR pszOrigin, NETWHO *pWho);
VOID NetWhoWipe(NETWHO *pWho);

/* Of all servers. What Windows keeps, if the user wanted that, stays. */
VOID NetWhoForget(VOID);

/* Whether somebody is there to be asked: never in front of a window that the user has closed. */
BOOL NetWhoMayAsk(HWND hwnd);

/* Asks, or takes what Windows has kept. After that they are known. bAgain: the last ones were wrong. bSecure: they
   are sent encrypted; the question says so if not. Returns 0 or an error of Windows, mostly ERROR_CANCELLED,
   or ERROR_NOT_AUTHENTICATED if nobody may be asked. */
DWORD NetWhoAsk(HWND hwnd, LPCWSTR pszOrigin, BOOL bAgain, BOOL bSecure);

/* Whether the server took them. Only then does Windows keep them, if the user wanted that. */
VOID NetWhoConfirm(LPCWSTR pszOrigin, const NETWHO *pWho, BOOL bRight);
