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
   BOOL bReplace;                         /* the user has said yes to that */
   volatile LONG iLast;                   /* which of the two has the address of the last file there; the thread */
   WCHAR aszLast[2][NETPATH_CCH];         /* writes the other one */
   WCHAR szPaths[1];                      /* each with a zero at its end */
} SEND;

static LPCWSTR
PathOf(const SEND *pSend, INT i)
{
   LPCWSTR psz = pSend->szPaths;

   while (i-- > 0)
      psz += lstrlenW(psz) + 1;
   return psz;
}

static LPCWSTR
NameOf(const SEND *pSend, INT i)
{
   return PathFindFileNameW(PathOf(pSend, i));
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
   WCHAR szUrl[NETPATH_CCH];
   NETWAITER waiter;
   DWORD dwError = NO_ERROR;
   INT i;

   waiter.hwnd = pWork->hwnd;
   waiter.pnNow = &pWork->bStopped;
   waiter.nJob = FALSE;
   for (i = 0; i < pSend->cFiles && !pWork->bStopped; i++) {
      if (GetFileAttributesExW(PathOf(pSend, i), GetFileExInfoStandard, &fad))
         pWork->cbAll += ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
   }

   for (i = 0; i < pSend->cFiles && !dwError; i++) {
      if (pWork->bStopped)
         return ERROR_CANCELLED;
      InterlockedExchange(&pSend->iNow, i);
      pSend->hFile = CreateFileW(PathOf(pSend, i), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
         FILE_FLAG_SEQUENTIAL_SCAN, NULL);
      if (pSend->hFile == INVALID_HANDLE_VALUE)
         return GetLastError();
      dwError = NetFtpPut(&waiter, pSend->szFolder, NameOf(pSend, i), pSend->bReplace, Source, pSend, szUrl);
      CloseHandle(pSend->hFile);
      if (!dwError) {
         lstrcpynW(pSend->aszLast[!pSend->iLast], szUrl, NETPATH_CCH);
         InterlockedExchange(&pSend->iLast, !pSend->iLast);
      }
   }
   return dwError;
}

static VOID
Title(const NETPROGRESS *pWork, LPWSTR psz, INT cch)
{
   const SEND *pSend = (const SEND *)pWork;
   WCHAR szFormat[128];
   INT i = pSend->iNow;

   LoadString(hAppInstance, pSend->cFiles == 1 ? IDS_NET_SENDING : IDS_NET_SENDINGOF, szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, NameOf(pSend, i), i + 1, pSend->cFiles);
}

/* ---- Before it begins ---- */

static BOOL
MayReplace(HWND hwnd, SEND *pSend, NETISTHERE pfnIsThere)
{
   WCHAR szFormat[128], sz[NETPROGRESS_CCH], szHead[64];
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
   LoadString(hAppInstance, IDS_NET_TITLE, szHead, COUNTOF(szHead));
   pSend->bReplace = MessageBox(hwnd, sz, szHead, MB_YESNO | MB_ICONQUESTION) == IDYES;
   return pSend->bReplace;
}

/* What the user chooses: one path, or a folder and then the names in it. Makes whole paths of them. */
static DWORD
AskWhich(HWND hwnd, LPWSTR *ppszPaths)
{
   LPWSTR pszChosen = LocalAlloc(LPTR, FILES_CCH * sizeof(WCHAR)), psz;
   LPCWSTR pszName;
   DWORD dwError = pszChosen ? NetFileAskWhich(hwnd, pszChosen, FILES_CCH - 1) : ERROR_NOT_ENOUGH_MEMORY;
   SIZE_T cch, cchFolder, cLeft;

   if (dwError) {
      LocalFree(pszChosen);
      return dwError;
   }
   cchFolder = lstrlenW(pszChosen);
   pszName = pszChosen + cchFolder + 1;
   if (!*pszName) {
      *ppszPaths = pszChosen;
      return NO_ERROR;
   }
   for (cch = 1; *pszName; pszName += lstrlenW(pszName) + 1)
      cch += cchFolder + lstrlenW(pszName) + 2;
   *ppszPaths = psz = LocalAlloc(LPTR, cch * sizeof(WCHAR));
   if (psz)
      for (pszName = pszChosen + cchFolder + 1, cLeft = cch; *pszName; pszName += lstrlenW(pszName) + 1) {
         /* A drive has its backslash already. */
         INT c = wnsprintfW(psz, (INT)cLeft, pszChosen[cchFolder - 1] == L'\\' ? L"%s%s" : L"%s\\%s", pszChosen,
            pszName);

         psz += c + 1;
         cLeft -= c + 1;
      }
   LocalFree(pszChosen);
   return *ppszPaths ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD
NetSend(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszPaths, NETISTHERE pfnIsThere, LPWSTR pszLast, LPWSTR pszName)
{
   LPWSTR pszAsked = NULL;
   LPCWSTR psz;
   SEND *pSend;
   DWORD dwError;
   INT c = 0;

   pszLast[0] = pszName[0] = CHAR_NULL;
   if (!pszPaths) {
      dwError = AskWhich(hwnd, &pszAsked);
      if (dwError)
         return dwError;
      pszPaths = pszAsked;
   }
   for (psz = pszPaths; *psz; psz += lstrlenW(psz) + 1)
      c++;
   pSend = LocalAlloc(LPTR, sizeof(*pSend) + (psz - pszPaths) * sizeof(WCHAR));
   if (pSend)
      CopyMemory(pSend->szPaths, pszPaths, (psz - pszPaths) * sizeof(WCHAR));
   LocalFree(pszAsked);
   if (!pSend)
      return ERROR_NOT_ENOUGH_MEMORY;

   pSend->cFiles = c;
   pSend->progress.pfnWork = Work;
   pSend->progress.pfnTitle = Title;
   lstrcpynW(pSend->szFolder, pszFolder, COUNTOF(pSend->szFolder));
   dwError = ERROR_CANCELLED;
   if (MayReplace(hwnd, pSend, pfnIsThere)) {
      dwError = NetProgressRun(hwnd, &pSend->progress);
      lstrcpynW(pszLast, pSend->aszLast[pSend->iLast], NETPATH_CCH);
      lstrcpynW(pszName, NameOf(pSend, pSend->iNow), NETTITLE_CCH);
   }
   NetProgressFree(&pSend->progress);
   return dwError;
}
