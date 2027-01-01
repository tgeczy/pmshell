/********************************************************************

   wfnetprogress.h

   Work that takes its time, in a thread, with a window that shows how
   far it is and can stop it.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETPROGRESS_CCH    384

/* The first thing in what the work needs. Made with LocalAlloc, all zero but for the functions. */
typedef struct NETPROGRESS {
   DWORD (*pfnWork)(struct NETPROGRESS *);                     /* in the thread; 0 or an error */
   VOID (*pfnTitle)(const struct NETPROGRESS *, LPWSTR psz, INT cch);
   VOID (*pfnStopped)(struct NETPROGRESS *);                   /* NULL, or called when the user stops it */
   VOID (*pfnFree)(struct NETPROGRESS *);                      /* NULL, or called before it is freed */
   HWND hwnd;                                                  /* questions come up in front of this window, */
   HWND hwndTell;                                              /* and this one gets uMsgTell with nTell in wParam when */
   UINT uMsgTell;                                              /* it is done, but not if it was stopped */
   WPARAM nTell;
   volatile LONG bOver;                                        /* it is done: the message alone may come from anybody */
   volatile LONG bStopped, bPaused;
   volatile LONG bHeld;                                        /* it has been paused; set back by the work itself */
   volatile LONG cAgain;                                       /* how often a file had to begin again after that */
   volatile LONG cbMoved;                                      /* only ever goes up, and round: for the speed */
   ULONGLONG cbDone, cbAll;                                    /* cbAll is 0 if nobody knows */
   DWORD dwError;
   LONG cOwners;
} NETPROGRESS;

/* Returns when it is done, with its error, or with ERROR_CANCELLED at once if the user stops it: then the thread may
   still be waiting for the server, and pWork has to live on. So it is let go of with NetProgressFree, always. */
DWORD NetProgressRun(HWND hwnd, NETPROGRESS *pWork);
VOID NetProgressFree(NETPROGRESS *pWork);

/* The same without a window of its own. hwnd, hwndTell, uMsgTell and nTell are set before. FALSE if it has not
   begun; then it is over, and dwError says why. */
BOOL NetProgressBegin(NETPROGRESS *pWork);
VOID NetProgressStop(NETPROGRESS *pWork);

/* How far it is, for a bar: 0 to 100, or PERCENT_UNKNOWN of percentbar.h. */
INT NetProgressPercent(const NETPROGRESS *pWork);

/* The work says so whenever it has moved some bytes. Waits while it is paused. 0, or ERROR_CANCELLED. */
DWORD NetProgressStep(NETPROGRESS *pWork, DWORD cb);

/* Before the program ends: what was stopped may still be putting things in order. Waits a few seconds at most. */
VOID NetProgressWait(VOID);
