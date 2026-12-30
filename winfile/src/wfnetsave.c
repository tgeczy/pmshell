/********************************************************************

   wfnetsave.c

   Saving a file from the network: see wfnetsave.h.

   It comes in a thread, under a name with ".part" at its end, and gets its
   own name when all of it is there. So nothing that breaks off looks like
   the file, and an older file is replaced only by a whole one.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetsave.h"
#include "wfnetfile.h"
#include "wfnetprogress.h"
#include "wfnetweb.h"

#include <shlwapi.h>

#define PATH_CCH        1024

typedef struct {
   NETPROGRESS progress;
   HANDLE hFile;
   volatile LONG bMade;                   /* szPart is there, and ours */
   WCHAR szUrl[NETPATH_CCH];
   WCHAR szName[NETTITLE_CCH];
   WCHAR szPath[PATH_CCH];
   WCHAR szPart[PATH_CCH + 24];
} SAVE;

/* ---- The thread ---- */

static DWORD WINAPI
Sink(VOID *pv, const BYTE *pb, DWORD cb, ULONGLONG cbAll)
{
   SAVE *pSave = pv;
   DWORD cbWritten;

   if (pSave->progress.bStopped)
      return ERROR_CANCELLED;
   if (!WriteFile(pSave->hFile, pb, cb, &cbWritten, NULL))
      return GetLastError();
   if (cbWritten != cb)
      return ERROR_DISK_FULL;
   pSave->progress.cbAll = cbAll;
   pSave->progress.cbDone += cb;
   return NO_ERROR;
}

/* Windows asks before it starts a program that came from elsewhere. Only NTFS can keep this. */
static VOID
MarkAsFromElsewhere(LPCWSTR pszPath)
{
   static const CHAR szMark[] = "[ZoneTransfer]\r\nZoneId=3\r\n";
   WCHAR szStream[PATH_CCH + 32];
   HANDLE hFile;
   DWORD cb;

   wnsprintfW(szStream, COUNTOF(szStream), L"%s:Zone.Identifier", pszPath);
   hFile = CreateFileW(szStream, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
   if (hFile != INVALID_HANDLE_VALUE) {
      WriteFile(hFile, szMark, sizeof(szMark) - 1, &cb, NULL);
      CloseHandle(hFile);
   }
}

static DWORD
Work(NETPROGRESS *pWork)
{
   SAVE *pSave = (SAVE *)pWork;
   NETWAITER waiter;
   DWORD dwError;

   if (pWork->bStopped)
      return ERROR_CANCELLED;
   waiter.hwnd = pWork->hwnd;
   waiter.pnNow = &pWork->bStopped;
   waiter.nJob = FALSE;
   pSave->hFile = CreateFileW(pSave->szPart, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_NEW,
      FILE_ATTRIBUTE_NORMAL, NULL);
   if (pSave->hFile == INVALID_HANDLE_VALUE)
      return GetLastError();
   InterlockedExchange(&pSave->bMade, TRUE);
   dwError = NetWebGet(&waiter, pSave->szUrl, Sink, pSave);
   if (!dwError && pWork->cbAll && pWork->cbDone != pWork->cbAll)
      dwError = ERROR_HANDLE_EOF;
   CloseHandle(pSave->hFile);

   if (!dwError && !pWork->bStopped) {
      MarkAsFromElsewhere(pSave->szPart);
      if (!MoveFileExW(pSave->szPart, pSave->szPath, MOVEFILE_REPLACE_EXISTING))
         dwError = GetLastError();
   }
   if (dwError || pWork->bStopped)
      DeleteFileW(pSave->szPart);
   return dwError;
}

/* The thread may be waiting for the server. The file goes when it lets go of it, or when the program ends. */
static VOID
Stopped(NETPROGRESS *pWork)
{
   SAVE *pSave = (SAVE *)pWork;

   if (pSave->bMade)
      DeleteFileW(pSave->szPart);
}

static VOID
Title(const NETPROGRESS *pWork, LPWSTR psz, INT cch)
{
   WCHAR szFormat[128];

   LoadString(hAppInstance, IDS_NET_SAVING, szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, ((const SAVE *)pWork)->szName);
}

DWORD
NetSave(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName)
{
   SAVE *pSave = LocalAlloc(LPTR, sizeof(*pSave));
   LPWSTR psz;
   DWORD dwError;

   if (!pSave)
      return ERROR_NOT_ENOUGH_MEMORY;
   pSave->progress.pfnWork = Work;
   pSave->progress.pfnTitle = Title;
   pSave->progress.pfnStopped = Stopped;
   lstrcpynW(pSave->szUrl, pszUrl, COUNTOF(pSave->szUrl));
   lstrcpynW(pSave->szName, pszName, COUNTOF(pSave->szName));
   lstrcpynW(pSave->szPath, pszName, MAX_PATH);
   for (psz = pSave->szPath; *psz; psz++)
      if (*psz < L' ' || StrChrW(L"\\/:*?\"<>|", *psz))
         *psz = L'_';
   dwError = NetFileAskWhere(hwnd, pSave->szPath, COUNTOF(pSave->szPath));
   if (!dwError) {
      wnsprintfW(pSave->szPart, COUNTOF(pSave->szPart), L"%s.%08lx.part", pSave->szPath, GetTickCount());
      dwError = NetProgressRun(hwnd, &pSave->progress);
   }
   NetProgressFree(&pSave->progress);
   return dwError;
}
