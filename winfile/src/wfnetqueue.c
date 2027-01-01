/********************************************************************

   wfnetqueue.c

   Uploads and downloads, one after the other: see wfnetqueue.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetqueue.h"
#include "wfnetsave.h"
#include "wfnetsend.h"

static NETJOB *s_apJobs[NETJOBS_MAX];     /* the oldest first */
static INT s_cJobs;
static WPARAM s_idLast;
static BOOL s_bPaused;

#define IsOver(pJob)    ((pJob)->nState != JOB_WAITING && (pJob)->nState != JOB_RUNNING)

NETJOB *
NetQueueNew(VOID)
{
   return LocalAlloc(LPTR, sizeof(NETJOB));
}

static VOID
Finish(NETJOB *pJob, JOBSTATE nState, DWORD dwError)
{
   if (pJob->bUpload)
      NetSendResult(pJob->pWork, pJob->szLast, pJob->szEnd);
   else
      lstrcpynW(pJob->szEnd, pJob->szName, COUNTOF(pJob->szEnd));
   pJob->nState = nState;
   pJob->dwError = dwError;
   NetProgressFree(pJob->pWork);
   pJob->pWork = NULL;
}

static VOID
BeginNext(VOID)
{
   INT i;

   for (i = 0; i < s_cJobs && !NetQueueNow(); i++) {
      NETJOB *pJob = s_apJobs[i];

      if (pJob->nState != JOB_WAITING)
         continue;
      pJob->nState = JOB_RUNNING;
      pJob->pWork->bPaused = s_bPaused;
      /* No thread to be had: it is told like any other end. */
      if (!NetProgressBegin(pJob->pWork))
         PostMessage(pJob->pWork->hwndTell, pJob->pWork->uMsgTell, pJob->id, 0);
   }
}

/* Room for one more: the oldest that is over goes. */
static BOOL
MakeRoom(VOID)
{
   INT i;

   if (s_cJobs < NETJOBS_MAX)
      return TRUE;
   for (i = 0; i < s_cJobs; i++)
      if (IsOver(s_apJobs[i])) {
         LocalFree(s_apJobs[i]);
         MoveMemory(&s_apJobs[i], &s_apJobs[i + 1], (--s_cJobs - i) * sizeof(s_apJobs[0]));
         return TRUE;
      }
   return FALSE;
}

BOOL
NetQueueAdd(NETJOB *pJob, HWND hwndTell, UINT uMsg)
{
   if (!MakeRoom()) {
      NetProgressFree(pJob->pWork);
      LocalFree(pJob);
      return FALSE;
   }
   if (!NetQueueBusy())
      s_bPaused = FALSE;
   pJob->id = ++s_idLast;
   pJob->nState = JOB_WAITING;
   pJob->pWork->hwndTell = hwndTell;
   pJob->pWork->uMsgTell = uMsg;
   pJob->pWork->nTell = pJob->id;
   s_apJobs[s_cJobs++] = pJob;
   BeginNext();
   return TRUE;
}

const NETJOB *
NetQueueOver(WPARAM id)
{
   NETJOB *pJob = (NETJOB *)NetQueueNow();
   DWORD dwError;

   if (!pJob || pJob->id != id || !pJob->pWork->bOver)
      return NULL;
   dwError = pJob->pWork->dwError;
   Finish(pJob, !dwError || (dwError & 0xFFFF0000) == NETERROR_LEFT ? JOB_DONE : JOB_FAILED, dwError);
   if (pJob->dwError == ERROR_CANCELLED)
      pJob->nState = JOB_STOPPED;
   BeginNext();
   return pJob;
}

const NETJOB *
NetQueueGet(INT i)
{
   return i >= 0 && i < s_cJobs ? s_apJobs[i] : NULL;
}

const NETJOB *
NetQueueNow(VOID)
{
   INT i;

   for (i = 0; i < s_cJobs; i++)
      if (s_apJobs[i]->nState == JOB_RUNNING)
         return s_apJobs[i];
   return NULL;
}

BOOL
NetQueueBusy(VOID)
{
   return NetQueueNow() != NULL;
}

VOID
NetQueuePause(BOOL bPause)
{
   const NETJOB *pJob = NetQueueNow();

   s_bPaused = bPause;
   if (pJob)
      InterlockedExchange(&pJob->pWork->bPaused, bPause);
}

BOOL
NetQueuePaused(VOID)
{
   return s_bPaused && NetQueueBusy();
}

static VOID
Stop(NETJOB *pJob)
{
   if (pJob->nState == JOB_RUNNING)
      NetProgressStop(pJob->pWork);
   Finish(pJob, JOB_STOPPED, ERROR_CANCELLED);
}

const NETJOB *
NetQueueStop(WPARAM id)
{
   INT i;

   for (i = 0; i < s_cJobs; i++)
      if (s_apJobs[i]->id == id && !IsOver(s_apJobs[i])) {
         Stop(s_apJobs[i]);
         BeginNext();
         return s_apJobs[i];
      }
   return NULL;
}

VOID
NetQueueStopAll(VOID)
{
   INT i;

   for (i = 0; i < s_cJobs; i++)
      if (!IsOver(s_apJobs[i]))
         Stop(s_apJobs[i]);
}
