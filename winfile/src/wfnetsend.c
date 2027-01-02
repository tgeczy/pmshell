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
#include "wfnetdavput.h"
#include "wfnetdevice.h"
#include "wfnetdeviceput.h"
#include "wfnettree.h"

#include <shlwapi.h>

#define FILES_CCH       0x10000

/* One of the three, by the address of the folder. */
typedef struct {
   NETFTPPUT *pFtp;
   NETDEVICEPUT *pDevice;
   NETDAVPUT dav;
} LINE;

typedef struct {
   NETPROGRESS progress;
   NETTREE *volatile pTree;               /* NULL until the folders have been read; then it stays as it is */
   volatile LONG iNow;                    /* in the tree: the one that is on its way, */
   volatile LONG nFile;                   /* and the how manieth file that is */
   HANDLE hFile;
   BOOL bBegun;                           /* some of the file may be there */
   ULONGLONG cbBefore;                    /* of the files that are there */
   WCHAR szFolder[NETPATH_CCH];           /* on the server */
   BOOL bReplace;                         /* the user has said yes to that */
   volatile LONG iLast;                   /* which of the two has the address of the last one there; the thread */
   WCHAR aszLast[2][NETPATH_CCH];         /* writes the other one */
   WCHAR szPaths[1];                      /* each with a zero at its end */
} SEND;

static LPCWSTR
NameOf(const SEND *pSend)
{
   const NETTREE *pTree = pSend->pTree;

   return PathFindFileNameW(pTree && pTree->c ? NetTreePath(pTree, pSend->iNow) : pSend->szPaths);
}

/* ---- The thread ---- */

static DWORD WINAPI
Source(VOID *pv, BYTE *pb, DWORD cbMax, DWORD *pcb)
{
   SEND *pSend = pv;
   LARGE_INTEGER liStart;

   if (!pb) {
      pSend->bBegun = TRUE;
      liStart.QuadPart = 0;
      pSend->progress.cbDone = pSend->cbBefore;
      return SetFilePointerEx(pSend->hFile, liStart, NULL, FILE_BEGIN) ? NO_ERROR : GetLastError();
   }
   if (!ReadFile(pSend->hFile, pb, cbMax, pcb, NULL))
      return GetLastError();
   pSend->progress.cbDone += *pcb;
   return NetProgressStep(&pSend->progress, *pcb);
}

/* Files from several folders can be copied together, and two of them may have one name. */
static BOOL
IsSecondOfName(const NETTREE *pTree, INT i)
{
   INT k;

   for (k = 0; pTree->pItems[i].bChosen && k < i; k++)
      if (pTree->pItems[k].bChosen && lstrcmpiW(NetTreeName(pTree, k), NetTreeName(pTree, i)) == 0)
         return TRUE;
   return FALSE;
}

/* One file or one folder. */
static DWORD
SendOne(SEND *pSend, LINE *pLine, INT i, BOOL bReplace)
{
   const NETTREEITEM *pItem = &pSend->pTree->pItems[i];
   LPCWSTR pszName = NetTreeName(pSend->pTree, i);
   LARGE_INTEGER cb;
   DWORD dwError;

   if (pItem->bFolder)
      return pLine->pFtp ? NetFtpFolder(pLine->pFtp, pszName) :
         pLine->pDevice ? NetDevicePutFolder(pLine->pDevice, pszName, &pSend->progress) : NetDavFolder(&pLine->dav, pszName);

   pSend->hFile = CreateFileW(NetTreePath(pSend->pTree, i), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
      FILE_FLAG_SEQUENTIAL_SCAN, NULL);
   if (pSend->hFile == INVALID_HANDLE_VALUE)
      return GetLastError();
   if (!GetFileSizeEx(pSend->hFile, &cb))
      dwError = GetLastError();
   else if (pLine->pFtp)
      dwError = NetFtpFile(pLine->pFtp, pszName, bReplace, Source, pSend);
   else if (pLine->pDevice && IsSecondOfName(pSend->pTree, i))
      dwError = ERROR_FILE_EXISTS;
   else if (pLine->pDevice) {
      /* Windows reads the file itself, while it is open here: nobody changes it meanwhile. */
      pSend->progress.cbDone = pSend->cbBefore;
      dwError = NetDevicePutFile(pLine->pDevice, pszName, NetTreePath(pSend->pTree, i), bReplace, cb.QuadPart,
         &pSend->progress);
   }
   else
      dwError = NetDavFile(&pLine->dav, pszName, bReplace, cb.QuadPart, Source, pSend);
   CloseHandle(pSend->hFile);
   if (!dwError)
      pSend->cbBefore += cb.QuadPart;
   return dwError;
}

static VOID
NoteLast(SEND *pSend, INT i)
{
   LPWSTR psz = pSend->aszLast[!pSend->iLast];

   if (!pSend->pTree->pItems[i].bChosen || !NetIndexBelow(pSend->szFolder, NetTreeName(pSend->pTree, i), psz))
      return;
   if (pSend->pTree->pItems[i].bFolder)
      StrCatBuffW(psz, L"/", NETPATH_CCH);
   InterlockedExchange(&pSend->iLast, !pSend->iLast);
}

static DWORD
Connect(const SEND *pSend, const NETWAITER *pWaiter, LINE *pLine)
{
   return NetFtpIs(pSend->szFolder) ? NetFtpBegin(pWaiter, pSend->szFolder, &pLine->pFtp) :
      NetDeviceIs(pSend->szFolder) ? NetDevicePutBegin(pWaiter, pSend->szFolder, &pLine->pDevice) :
      NetDavBegin(pWaiter, pSend->szFolder, &pLine->dav);
}

static VOID
HangUp(LINE *pLine)
{
   if (pLine->pFtp)
      NetFtpEnd(pLine->pFtp);
   NetDevicePutEnd(pLine->pDevice);
   pLine->pFtp = NULL;
   pLine->pDevice = NULL;
}

/* A server does not wait for ever: if the line was gone after a pause, this file begins again, on a new one. */
static DWORD
SendUntilThere(SEND *pSend, const NETWAITER *pWaiter, LINE *pLine, INT i)
{
   NETPROGRESS *pWork = &pSend->progress;
   DWORD dwError;

   pSend->bBegun = FALSE;
   for (;;) {
      InterlockedExchange(&pWork->bHeld, FALSE);
      dwError = NetProgressStep(pWork, 0);
      /* What is there of it then is ours, and may be replaced. */
      if (!dwError)
         dwError = SendOne(pSend, pLine, i, pSend->bReplace || pSend->bBegun);
      if (!dwError || !pWork->bHeld || pWork->bStopped)
         return dwError;
      InterlockedIncrement(&pWork->cAgain);
      HangUp(pLine);
      dwError = Connect(pSend, pWaiter, pLine);
      if (dwError)
         return dwError;
   }
}

static DWORD
Work(NETPROGRESS *pWork)
{
   SEND *pSend = (SEND *)pWork;
   LINE line;
   NETTREE *pTree = NULL;
   NETWAITER waiter;
   DWORD dwError;
   INT i;

   ZeroMemory(&line, sizeof(line));
   waiter.hwnd = pWork->hwnd;
   waiter.pnNow = &pWork->bStopped;
   waiter.nJob = FALSE;
   dwError = NetTreeRead(pSend->szPaths, &pWork->bStopped, &pTree);
   if (dwError)
      return dwError;
   InterlockedExchangePointer((PVOID volatile *)&pSend->pTree, pTree);
   pWork->cbAll = pTree->cbAll;

   dwError = Connect(pSend, &waiter, &line);
   for (i = 0; i < pTree->c && !dwError; i++) {
      InterlockedExchange(&pSend->iNow, i);
      if (!pTree->pItems[i].bFolder)
         InterlockedIncrement(&pSend->nFile);
      dwError = SendUntilThere(pSend, &waiter, &line, i);
      if (!dwError)
         NoteLast(pSend, i);
   }
   HangUp(&line);
   return dwError;
}

static VOID
Free(NETPROGRESS *pWork)
{
   NetTreeFree(((SEND *)pWork)->pTree);
}

static VOID
Title(const NETPROGRESS *pWork, LPWSTR psz, INT cch)
{
   const SEND *pSend = (const SEND *)pWork;
   const NETTREE *pTree = pSend->pTree;
   WCHAR szFormat[128];
   INT cFiles = pTree ? pTree->cFiles : 0;

   LoadString(hAppInstance, cFiles < 2 ? IDS_NET_SENDING : IDS_NET_SENDINGOF, szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, NameOf(pSend), max(pSend->nFile, 1), cFiles);
}

/* ---- Before it begins ---- */

static BOOL
MayReplace(HWND hwnd, SEND *pSend, NETISTHERE pfnIsThere)
{
   WCHAR szFormat[256], sz[NETPROGRESS_CCH + 128], szHead[64];
   LPCWSTR psz, pszThere = NULL;
   INT cFiles = 0, cFolders = 0;
   NETTHERE there;

   for (psz = pSend->szPaths; *psz; psz += lstrlenW(psz) + 1) {
      there = pfnIsThere(PathFindFileNameW(psz));
      if (there == NETTHERE_NOTHING)
         continue;
      pszThere = PathFindFileNameW(psz);
      if (there == NETTHERE_FOLDER)
         cFolders++;
      else
         cFiles++;
   }
   if (!pszThere)
      return TRUE;
   LoadString(hAppInstance, cFolders ? (cFiles + cFolders == 1 ? IDS_NET_MERGE : IDS_NET_MERGEMANY) :
      cFiles == 1 ? IDS_NET_REPLACE : IDS_NET_REPLACEMANY, szFormat, COUNTOF(szFormat));
   if (cFiles + cFolders == 1)
      wnsprintfW(sz, COUNTOF(sz), szFormat, pszThere);
   else
      wnsprintfW(sz, COUNTOF(sz), szFormat, cFiles + cFolders);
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

VOID
NetSendName(const NETPROGRESS *pWork, LPWSTR psz, INT cch)
{
   const SEND *pSend = (const SEND *)pWork;
   WCHAR szFormat[64];
   LPCWSTR pszPath;
   INT c = 0;

   for (pszPath = pSend->szPaths; *pszPath; pszPath += lstrlenW(pszPath) + 1)
      c++;
   if (c < 2 || !LoadString(hAppInstance, IDS_JOB_ANDMORE, szFormat, COUNTOF(szFormat)))
      lstrcpynW(psz, PathFindFileNameW(pSend->szPaths), cch);
   else
      wnsprintfW(psz, cch, szFormat, PathFindFileNameW(pSend->szPaths), c - 1);
}

VOID
NetSendResult(const NETPROGRESS *pWork, LPWSTR pszLast, LPWSTR pszName)
{
   const SEND *pSend = (const SEND *)pWork;

   lstrcpynW(pszLast, pSend->aszLast[pSend->iLast], NETPATH_CCH);
   lstrcpynW(pszName, NameOf(pSend), NETTITLE_CCH);
}

DWORD
NetSendNew(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszPaths, NETISTHERE pfnIsThere, NETPROGRESS **ppWork)
{
   LPWSTR pszAsked = NULL;
   LPCWSTR psz;
   SEND *pSend;
   DWORD dwError;

   *ppWork = NULL;
   if (!pszPaths) {
      dwError = AskWhich(hwnd, &pszAsked);
      if (dwError)
         return dwError;
      pszPaths = pszAsked;
   }
   for (psz = pszPaths; *psz; psz += lstrlenW(psz) + 1)
      ;
   pSend = LocalAlloc(LPTR, sizeof(*pSend) + (psz - pszPaths) * sizeof(WCHAR));
   if (pSend)
      CopyMemory(pSend->szPaths, pszPaths, (psz - pszPaths) * sizeof(WCHAR));
   LocalFree(pszAsked);
   if (!pSend)
      return ERROR_NOT_ENOUGH_MEMORY;

   pSend->progress.pfnWork = Work;
   pSend->progress.pfnTitle = Title;
   pSend->progress.pfnFree = Free;
   lstrcpynW(pSend->szFolder, pszFolder, COUNTOF(pSend->szFolder));
   if (!MayReplace(hwnd, pSend, pfnIsThere)) {
      NetProgressFree(&pSend->progress);
      return ERROR_CANCELLED;
   }
   *ppWork = &pSend->progress;
   return NO_ERROR;
}
