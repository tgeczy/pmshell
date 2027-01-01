/********************************************************************

   wfnetqueue.h

   The uploads and downloads that wait, run and are over: one at a time, in
   the order they came. It has no window, and is for the thread of one.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetplace.h"
#include "wfnetprogress.h"
#include "wfnetshare.h"

#define NETJOBS_MAX     64

typedef enum { JOB_WAITING, JOB_RUNNING, JOB_DONE, JOB_FAILED, JOB_STOPPED } JOBSTATE;

typedef struct {
   NETPROGRESS *pWork;                    /* NULL when it is over */
   BOOL bUpload;
   WCHAR szName[NETTITLE_CCH];
   WCHAR szWhere[NETTITLE_CCH];           /* the name of the folder it goes to, */
   WCHAR szFolder[NETPATH_CCH];           /* and its address; for a download the path of the file */
   INT nView;                             /* a NETVIEW: what is to be done with a file then */
   WCHAR szFrom[NETPATH_CCH];             /* the line the user was on */
   WPARAM id;                             /* from here on the queue fills it in */
   JOBSTATE nState;
   DWORD dwError;                         /* also of one that is done, if something had to be left out */
   WCHAR szLast[NETPATH_CCH];             /* an upload that is over: the last one there, or nothing, */
   WCHAR szEnd[NETTITLE_CCH];             /* and the name of the one it ended with */
} NETJOB;

/* A new one, all zero, for the caller to fill in. Then it belongs to the queue, also if that returns FALSE: there are
   too many. hwndTell gets uMsg with the id in wParam when one is done. */
NETJOB *NetQueueNew(VOID);
BOOL NetQueueAdd(NETJOB *pJob, HWND hwndTell, UINT uMsg);

/* On uMsg. The job that is over now, or NULL if there is no such; the next one has begun. */
const NETJOB *NetQueueOver(WPARAM id);

const NETJOB *NetQueueGet(INT i);         /* NULL after the last */
const NETJOB *NetQueueNow(VOID);          /* the one that runs, or NULL */
BOOL NetQueueBusy(VOID);

/* All of it rests: what runs keeps its place as long as the server waits. */
VOID NetQueuePause(BOOL bPause);
BOOL NetQueuePaused(VOID);

/* The job with this id, if it is not over. */
const NETJOB *NetQueueStop(WPARAM id);
VOID NetQueueStopAll(VOID);
