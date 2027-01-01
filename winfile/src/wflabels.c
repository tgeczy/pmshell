/********************************************************************

   wflabels.c

   The labels of the drives, for the drive bar: see wflabels.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wflabels.h"
#include "../../src/parcel.h"

#define LABEL_CCH    (MAX_PATH + 1)
#define SHOWN_CCH    14          /* a longer label is cut on the drive bar, never in what is spoken */
#define LETTERS      26

typedef struct _LABELJOB {
   HWND  hwndDrives;
   DRIVE drive;
   BOOL  bRead;
   WCHAR szLabel[LABEL_CCH];
} LABELJOB;

/* Only the thread of the windows touches these. */
static struct {
   BOOL  bBusy;
   BOOL  bKnown;
   WCHAR szLabel[LABEL_CCH];
} s_aLabels[LETTERS];

static DWORD WINAPI
ReadThread(LPVOID pv)
{
   LABELJOB *pJob = (LABELJOB *)pv;
   WCHAR szRoot[] = L"A:\\";

   szRoot[0] = (WCHAR)(L'A' + pJob->drive);
   pJob->bRead = GetVolumeInformation(szRoot, pJob->szLabel, COUNTOF(pJob->szLabel), NULL, NULL, NULL, NULL, 0);
   if (!pJob->bRead)
      pJob->szLabel[0] = CHAR_NULL;

   if (!Parcel_Post(pJob->hwndDrives, FS_LABELREAD, 0, pJob))
      LocalFree(pJob);
   return 0;
}

/* A floppy drive is left alone: it is slow, loud, and mostly empty. */
static BOOL
IsForReading(DRIVE drive)
{
   if (drive < 0 || drive >= LETTERS)
      return FALSE;

   switch (aDriveInfo[drive].uType) {
   case DRIVE_FIXED:
   case DRIVE_CDROM:
   case DRIVE_RAMDISK:
      return TRUE;
   case DRIVE_REMOVABLE:
      return drive >= 2;
   }

   return FALSE;
}

VOID
LabelsRead(HWND hwndDrives)
{
   DRIVEIND i;

   for (i = 0; i < cDrives; i++) {
      DRIVE drive = rgiDrive[i];
      LABELJOB *pJob;

      if (!IsForReading(drive) || s_aLabels[drive].bBusy)
         continue;

      pJob = (LABELJOB *)LocalAlloc(LPTR, sizeof(*pJob));
      if (!pJob)
         return;

      pJob->hwndDrives = hwndDrives;
      pJob->drive = drive;
      s_aLabels[drive].bBusy = QueueUserWorkItem(ReadThread, pJob, WT_EXECUTELONGFUNCTION);
      if (!s_aLabels[drive].bBusy)
         LocalFree(pJob);
   }
}

BOOL
LabelsStore(HWND hwndDrives, LPARAM lParam, DRIVE *pDrive)
{
   LABELJOB *pJob = (LABELJOB *)Parcel_Take(hwndDrives, FS_LABELREAD, lParam);
   DRIVE drive;
   BOOL bOther;

   if (!pJob)
      return FALSE;
   drive = pJob->drive;
   bOther = s_aLabels[drive].bKnown != pJob->bRead || lstrcmp(s_aLabels[drive].szLabel, pJob->szLabel) != 0;

   s_aLabels[drive].bBusy = FALSE;
   s_aLabels[drive].bKnown = pJob->bRead;
   lstrcpyn(s_aLabels[drive].szLabel, pJob->szLabel, LABEL_CCH);
   LocalFree(pJob);

   *pDrive = drive;
   return bOther;
}

/* What is known already of a drive in the network. To ask now could take half a minute. */
static BOOL
GetShare(DRIVE drive, LPWSTR pszLabel, INT cchLabel)
{
   PDRIVEINFO pInfo = &aDriveInfo[drive];

   if (pInfo->bUpdating || !pInfo->sNetCon.bValid || !pInfo->lpConnectInfo ||
      !pInfo->lpConnectInfo->lpRemoteName ||
      (pInfo->sNetCon.dwRetVal != ERROR_SUCCESS && !pInfo->bRemembered))
      return FALSE;

   lstrcpyn(pszLabel, pInfo->lpConnectInfo->lpRemoteName, cchLabel);
   return pszLabel[0] != CHAR_NULL;
}

BOOL
LabelsGet(DRIVE drive, LPWSTR pszLabel, INT cchLabel)
{
   pszLabel[0] = CHAR_NULL;

   if (drive < 0 || drive >= LETTERS)
      return FALSE;
   if (aDriveInfo[drive].uType == DRIVE_REMOTE)
      return GetShare(drive, pszLabel, cchLabel);
   if (!IsForReading(drive))
      return FALSE;

   lstrcpyn(pszLabel, s_aLabels[drive].szLabel, cchLabel);
   return s_aLabels[drive].bKnown;
}

INT
LabelsWidth(HDC hdc)
{
   WCHAR szLabel[LABEL_CCH];
   TEXTMETRIC tm;
   SIZE size;
   INT dxMost, dx = 0;
   DRIVEIND i;

   GetTextMetrics(hdc, &tm);
   dxMost = SHOWN_CCH * tm.tmAveCharWidth;

   for (i = 0; i < cDrives; i++) {
      if (LabelsGet(rgiDrive[i], szLabel, COUNTOF(szLabel)) && szLabel[0] &&
         GetTextExtentPoint32(hdc, szLabel, lstrlen(szLabel), &size))
         dx = max(dx, size.cx);
   }

   return dx ? min(dx, dxMost) + tm.tmAveCharWidth : 0;
}
