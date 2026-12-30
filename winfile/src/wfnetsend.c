/********************************************************************

   wfnetsend.c

   Uploading files: see wfnetsend.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetsend.h"
#include "wfnetfile.h"
#include "wfnetftp.h"
#include "wfnetprogress.h"

#include <shlwapi.h>

#define FILES_CCH       0x10000

typedef struct {
   NETPROGRESS progress;
   INT cFiles;
   volatile LONG iNow;                    /* the one that is on its way */
   HANDLE hFile;
   WCHAR szFolder[NETPATH_CCH];           /* on the server */
   WCHAR szLast[NETPATH_CCH];
   WCHAR szFiles[FILES_CCH];              /* as NetFileAskWhich gives them */
} SEND;

/* One path alone, or the names behind their folder. */
static LPCWSTR
NameOf(const SEND *pSend, INT i)
{
   LPCWSTR psz = pSend->szFiles;

   if (pSend->cFiles == 1)
      return PathFindFileNameW(psz);
   for (i++; i > 0; i--)
      psz += lstrlenW(psz) + 1;
   return psz;
}

static VOID
PathOf(const SEND *pSend, INT i, LPWSTR pszPath)
{
   if (pSend->cFiles == 1)
      lstrcpynW(pszPath, pSend->szFiles, NETPATH_CCH);
   else if (!PathCombineW(pszPath, pSend->szFiles, NameOf(pSend, i)))
      pszPath[0] = CHAR_NULL;
}

static VOID
CountFiles(SEND *pSend)
{
   LPCWSTR psz = pSend->szFiles + lstrlenW(pSend->szFiles) + 1;

   for (; *psz; psz += lstrlenW(psz) + 1)
      pSend->cFiles++;
   if (!pSend->cFiles)
      pSend->cFiles = 1;
}

/* ---- The thread ---- */

static DWORD WINAPI
Source(VOID *pv, BYTE *pb, DWORD cbMax, DWORD *pcb)
{
   SEND *pSend = pv;

   if (pSend->progress.bStopped)
      return ERROR_CANCELLED;
   if (!ReadFile(pSend->hFile, pb, cbMax, pcb, NULL))
      return GetLastError();
   pSend->progress.cbDone += *pcb;
   return NO_ERROR;
}

static DWORD
Work(NETPROGRESS *pWork)
{
   SEND *pSend = (SEND *)pWork;
   WIN32_FILE_ATTRIBUTE_DATA fad;
   WCHAR szPath[NETPATH_CCH], szUrl[NETPATH_CCH];
   NETWAITER waiter;
   DWORD dwError = NO_ERROR;
   INT i;

   waiter.hwnd = pWork->hwnd;
   waiter.pnNow = &pWork->bStopped;
   waiter.nJob = FALSE;
   for (i = 0; i < pSend->cFiles; i++) {
      PathOf(pSend, i, szPath);
      if (GetFileAttributesExW(szPath, GetFileExInfoStandard, &fad))
         pWork->cbAll += ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
   }

   for (i = 0; i < pSend->cFiles && !dwError; i++) {
      InterlockedExchange(&pSend->iNow, i);
      PathOf(pSend, i, szPath);
      pSend->hFile = CreateFileW(szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN,
         NULL);
      if (pSend->hFile == INVALID_HANDLE_VALUE)
         return GetLastError();
      dwError = NetFtpPut(&waiter, pSend->szFolder, NameOf(pSend, i), Source, pSend, szUrl);
      CloseHandle(pSend->hFile);
      if (!dwError)
         lstrcpynW(pSend->szLast, szUrl, COUNTOF(pSend->szLast));
   }
   return dwError;
}

static VOID
Title(const NETPROGRESS *pWork, LPWSTR psz, INT cch)
{
   const SEND *pSend = (const SEND *)pWork;
   WCHAR szFormat[128];

   LoadString(hAppInstance, pSend->cFiles == 1 ? IDS_NET_SENDING : IDS_NET_SENDINGOF, szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, NameOf(pSend, pSend->iNow), (INT)pSend->iNow + 1, pSend->cFiles);
}

/* ---- Before it begins ---- */

static BOOL
MayReplace(HWND hwnd, const SEND *pSend, NETISTHERE pfnIsThere)
{
   WCHAR szFormat[128], sz[NETPROGRESS_CCH], szTitle[64];
   LPCWSTR pszThere = NULL;
   INT i, c = 0;

   for (i = 0; i < pSend->cFiles; i++)
      if (pfnIsThere(NameOf(pSend, i))) {
         pszThere = NameOf(pSend, i);
         c++;
      }
   if (!c)
      return TRUE;
   LoadString(hAppInstance, c == 1 ? IDS_NET_REPLACE : IDS_NET_REPLACEMANY, szFormat, COUNTOF(szFormat));
   if (c == 1)
      wnsprintfW(sz, COUNTOF(sz), szFormat, pszThere);
   else
      wnsprintfW(sz, COUNTOF(sz), szFormat, c);
   LoadString(hAppInstance, IDS_NET_TITLE, szTitle, COUNTOF(szTitle));
   return MessageBox(hwnd, sz, szTitle, MB_YESNO | MB_ICONQUESTION) == IDYES;
}

DWORD
NetSend(HWND hwnd, LPCWSTR pszFolder, NETISTHERE pfnIsThere, LPWSTR pszLast, LPWSTR pszName)
{
   SEND *pSend = LocalAlloc(LPTR, sizeof(*pSend));
   DWORD dwError;

   pszLast[0] = pszName[0] = CHAR_NULL;
   if (!pSend)
      return ERROR_NOT_ENOUGH_MEMORY;
   pSend->progress.pfnWork = Work;
   pSend->progress.pfnTitle = Title;
   lstrcpynW(pSend->szFolder, pszFolder, COUNTOF(pSend->szFolder));
   dwError = NetFileAskWhich(hwnd, pSend->szFiles, COUNTOF(pSend->szFiles) - 1);
   if (!dwError) {
      CountFiles(pSend);
      if (MayReplace(hwnd, pSend, pfnIsThere)) {
         dwError = NetProgressRun(hwnd, &pSend->progress);
         lstrcpynW(pszLast, pSend->szLast, NETPATH_CCH);
         lstrcpynW(pszName, NameOf(pSend, pSend->iNow), NETTITLE_CCH);
      }
      else
         dwError = ERROR_CANCELLED;
   }
   NetProgressFree(&pSend->progress);
   return dwError;
}
