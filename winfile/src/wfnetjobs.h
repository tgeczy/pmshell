/********************************************************************

   wfnetjobs.h

   The Transfers window: the uploads and downloads of wfnetqueue.h in a list,
   with an icon beside the clock while there are any. Closing it only puts it
   away. It is a window of the same thread as the Network window.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetqueue.h"

typedef struct {
   /* One is over. TRUE if the user has seen or heard of it there. */
   BOOL (*pfnOver)(const NETJOB *pJob);
   VOID (*pfnGoTo)(LPCWSTR pszFolder);       /* shows this folder of a server */
   VOID (*pfnAllOver)(BOOL bCanceled);                 /* nothing runs any more: what was kept for it can go */
   VOID (*pfnPutAway)(VOID);                 /* and the user has put the window away, too */
} NETJOBSOWNER;

/* The job belongs to the queue then. FALSE if there are too many, or no window for it. */
BOOL NetJobsAdd(const NETJOBSOWNER *pOwner, NETJOB *pJob);

VOID NetJobsShow(const NETJOBSOWNER *pOwner);
BOOL NetJobsIsShown(VOID);

/* For the message loop: TRUE if it was one for this window. */
BOOL NetJobsKey(MSG *pMsg);
VOID NetJobsEnd(VOID);
