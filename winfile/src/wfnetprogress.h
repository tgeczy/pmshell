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
   HWND hwnd;                                                  /* the window, for questions in front of it */
   volatile LONG bStopped;
   ULONGLONG cbDone, cbAll;                                    /* cbAll is 0 if nobody knows */
   DWORD dwError;
   LONG cOwners;
} NETPROGRESS;

/* Returns when it is done, with its error, or with ERROR_CANCELLED at once if the user stops it: then the thread may
   still be waiting for the server, and pWork has to live on. So it is let go of with NetProgressFree, always. */
DWORD NetProgressRun(HWND hwnd, NETPROGRESS *pWork);
VOID NetProgressFree(NETPROGRESS *pWork);

/* Before the program ends: what was stopped may still be putting things in order. Waits a few seconds at most. */
VOID NetProgressWait(VOID);
