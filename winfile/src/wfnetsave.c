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

   if (!WriteFile(pSave->hFile, pb, cb, &cbWritten, NULL))
      return GetLastError();
   if (cbWritten != cb)
      return ERROR_DISK_FULL;
   pSave->progress.cbAll = cbAll;
   pSave->progress.cbDone += cb;
   return NetProgressStep(&pSave->progress, cb);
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
   for (;;) {
      InterlockedExchange(&pWork->bHeld, FALSE);
      dwError = NetProgressStep(pWork, 0);
      if (!dwError)
         dwError = NetWebGet(&waiter, pSave->szUrl, Sink, pSave);
      if (!dwError && pWork->cbAll && pWork->cbDone != pWork->cbAll)
         dwError = ERROR_HANDLE_EOF;
      if (!dwError || !pWork->bHeld || pWork->bStopped)
         break;
      /* The server did not wait as long as the user has paused it. */
      InterlockedIncrement(&pWork->cAgain);
      pWork->cbDone = 0;
      SetFilePointer(pSave->hFile, 0, NULL, FILE_BEGIN);
      SetEndOfFile(pSave->hFile);
   }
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

/* The path for it in this folder, if one that is there may go. */
static DWORD
PathIn(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszName, LPWSTR pszPath)
{
   WCHAR szFormat[128], sz[NETPROGRESS_CCH], szHead[64];
   INT cch = lstrlenW(pszFolder);

   if (cch + lstrlenW(pszName) + 2 > PATH_CCH)
      return ERROR_FILENAME_EXCED_RANGE;
   wnsprintfW(pszPath, PATH_CCH, cch && pszFolder[cch - 1] == L'\\' ? L"%s%s" : L"%s\\%s", pszFolder, pszName);
   if (GetFileAttributesW(pszPath) == INVALID_FILE_ATTRIBUTES)
      return NO_ERROR;
   LoadString(hAppInstance, IDS_NET_REPLACE, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, pszName);
   LoadString(hAppInstance, IDS_NET_TITLE, szHead, COUNTOF(szHead));
   return MessageBox(hwnd, sz, szHead, MB_YESNO | MB_ICONQUESTION) == IDYES ? NO_ERROR : ERROR_CANCELLED;
}

DWORD
NetSave(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName, LPCWSTR pszFolder)
{
   NETPROGRESS *pWork;
   DWORD dwError = NetSaveNew(hwnd, pszUrl, pszName, pszFolder, &pWork);

   if (!dwError) {
      dwError = NetProgressRun(hwnd, pWork);
      NetProgressFree(pWork);
   }
   return dwError;
}

LPCWSTR
NetSavePath(const NETPROGRESS *pWork)
{
   return ((const SAVE *)pWork)->szPath;
}

DWORD
NetSaveNew(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName, LPCWSTR pszFolder, NETPROGRESS **ppWork)
{
   SAVE *pSave = LocalAlloc(LPTR, sizeof(*pSave));
   WCHAR szName[MAX_PATH];
   LPWSTR psz;
   DWORD dwError;

   if (!pSave)
      return ERROR_NOT_ENOUGH_MEMORY;
   pSave->progress.pfnWork = Work;
   pSave->progress.pfnTitle = Title;
   pSave->progress.pfnStopped = Stopped;
   lstrcpynW(pSave->szUrl, pszUrl, COUNTOF(pSave->szUrl));
   lstrcpynW(pSave->szName, pszName, COUNTOF(pSave->szName));
   lstrcpynW(szName, pszName, COUNTOF(szName));
   for (psz = szName; *psz; psz++)
      if (*psz < L' ' || StrChrW(L"\\/:*?\"<>|", *psz))
         *psz = L'_';
   if (pszFolder)
      dwError = PathIn(hwnd, pszFolder, szName, pSave->szPath);
   else {
      lstrcpynW(pSave->szPath, szName, COUNTOF(pSave->szPath));
      dwError = NetFileAskWhere(hwnd, pSave->szPath, COUNTOF(pSave->szPath));
   }
   if (dwError) {
      NetProgressFree(&pSave->progress);
      return dwError;
   }
   wnsprintfW(pSave->szPart, COUNTOF(pSave->szPart), L"%s.%08lx.part", pSave->szPath, GetTickCount());
   *ppWork = &pSave->progress;
   return NO_ERROR;
}
