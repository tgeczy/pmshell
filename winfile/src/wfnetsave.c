/********************************************************************

   wfnetsave.c

   Saving files and folders from the network: see wfnetsave.h.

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
#include "wfnetfetch.h"
#include "wfnetdevice.h"
#include "../../src/safename.h"

#include <shlwapi.h>

#define PATH_CCH        1024

typedef struct {
   NETPROGRESS progress;
   NETTREE *volatile pTree;               /* of a folder, when it has been read; then it stays as it is */
   volatile LONG iNow;                    /* in the tree: the one that is on its way, */
   volatile LONG nFile;                   /* and the how manieth file that is */
   BOOL bReplace;                         /* a folder that is there may be added to */
   ULONGLONG cbFile, cbFileAll;           /* of the file that is on its way */
   HANDLE hFile;
   volatile LONG bMade;                   /* szPart is there, and ours */
   WCHAR szUrl[NETPATH_CCH];
   WCHAR szName[NETTITLE_CCH];
   WCHAR szPath[PATH_CCH];
   WCHAR szPart[PATH_CCH + 24];
} SAVE;

#define IsFolder(pSave)    ((pSave)->szUrl[lstrlenW((pSave)->szUrl) - 1] == L'/')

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
   pSave->cbFileAll = cbAll;
   pSave->cbFile += cb;
   if (!pSave->pTree)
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

/* A name that is free: "a.txt" and "A.txt" are two files on many servers. */
static BOOL
FindFree(LPWSTR pszPath)
{
   WCHAR szBegin[PATH_CCH], szNew[PATH_CCH];
   LPCWSTR pszDot = PathFindExtensionW(pszPath);
   INT n;

   if (GetFileAttributesW(pszPath) == INVALID_FILE_ATTRIBUTES)
      return TRUE;
   lstrcpynW(szBegin, pszPath, (INT)(pszDot - pszPath) + 1);
   for (n = 2; n < 1000; n++) {
      wnsprintfW(szNew, COUNTOF(szNew), L"%s (%d)%s", szBegin, n, pszDot);
      if (GetFileAttributesW(szNew) == INVALID_FILE_ATTRIBUTES) {
         lstrcpynW(pszPath, szNew, PATH_CCH);
         return TRUE;
      }
   }
   return FALSE;
}

/* ppFtp: see wfnetftp.h; NULL if it is not one of many. */
static DWORD
SaveOne(SAVE *pSave, const NETWAITER *pWaiter, NETFTPPUT **ppFtp, LPCWSTR pszUrl, LPCWSTR pszPath)
{
   NETPROGRESS *pWork = &pSave->progress;
   DWORD dwError;

   InterlockedExchange(&pSave->bMade, FALSE);
   wnsprintfW(pSave->szPart, COUNTOF(pSave->szPart), L"%s.%08lx.part", pszPath, GetTickCount());
   pSave->hFile = CreateFileW(pSave->szPart, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_NEW,
      FILE_ATTRIBUTE_NORMAL, NULL);
   if (pSave->hFile == INVALID_HANDLE_VALUE)
      return GetLastError();
   InterlockedExchange(&pSave->bMade, TRUE);
   for (;;) {
      pSave->cbFile = pSave->cbFileAll = 0;
      InterlockedExchange(&pWork->bHeld, FALSE);
      dwError = NetProgressStep(pWork, 0);
      if (!dwError)
         dwError = ppFtp && *ppFtp ? NetFtpGetNext(*ppFtp, pszUrl, Sink, pSave) :
            NetWebGet(pWaiter, pszUrl, Sink, pSave);
      if (!dwError && pSave->cbFileAll && pSave->cbFile != pSave->cbFileAll)
         dwError = ERROR_HANDLE_EOF;
      if (!dwError || !pWork->bHeld || pWork->bStopped)
         break;
      /* The server did not wait as long as the user has paused it. */
      InterlockedIncrement(&pWork->cAgain);
      pWork->cbDone -= pSave->cbFile;
      SetFilePointer(pSave->hFile, 0, NULL, FILE_BEGIN);
      SetEndOfFile(pSave->hFile);
      if (ppFtp && *ppFtp) {
         NetFtpEnd(*ppFtp);
         dwError = NetFtpBegin(pWaiter, pSave->szUrl, ppFtp);
         if (dwError)
            break;
      }
   }
   CloseHandle(pSave->hFile);

   if (!dwError && !pWork->bStopped) {
      /* Not what is on a device of the user, no more than on a drive. */
      if (!NetDeviceIs(pSave->szUrl) || NetDeviceIsMedia(pSave->szUrl))
         MarkAsFromElsewhere(pSave->szPart);

      /* Another one of that name may have come while this one was waiting or on its way: nobody was asked about that. */
      if (pSave->bReplace || pszPath != pSave->szPath) {
         if (!MoveFileExW(pSave->szPart, pszPath, MOVEFILE_REPLACE_EXISTING))
            dwError = GetLastError();
      }
      else if (!FindFree(pSave->szPath))
         dwError = ERROR_FILE_EXISTS;
      else if (!MoveFileExW(pSave->szPart, pSave->szPath, 0))
         dwError = GetLastError();
   }
   if (dwError || pWork->bStopped)
      DeleteFileW(pSave->szPart);
   return dwError;
}

static DWORD
MakeFolder(LPCWSTR pszPath)
{
   DWORD dwAttributes;

   if (CreateDirectoryW(pszPath, NULL))
      return NO_ERROR;
   dwAttributes = GetFileAttributesW(pszPath);
   return dwAttributes == INVALID_FILE_ATTRIBUTES ? ERROR_PATH_NOT_FOUND :
      dwAttributes & FILE_ATTRIBUTE_DIRECTORY ? NO_ERROR : ERROR_ALREADY_EXISTS;
}

/* What the server does not give out is left behind, and the rest comes all the same. */
static DWORD
SaveTree(SAVE *pSave, const NETWAITER *pWaiter, NETFTPPUT **ppFtp, NETTREE *pTree, INT *pcLeft)
{
   WCHAR szPath[PATH_CCH];
   DWORD dwError = NO_ERROR;
   INT i;

   for (i = 0; i < pTree->c && !dwError; i++) {
      InterlockedExchange(&pSave->iNow, i);
      if (pSave->progress.bStopped)
         return ERROR_CANCELLED;
      if (pTree->pItems[i].bFolder) {
         dwError = MakeFolder(NetTreePath(pTree, i));
         continue;
      }
      InterlockedIncrement(&pSave->nFile);
      lstrcpynW(szPath, NetTreePath(pTree, i), COUNTOF(szPath));
      if (!pSave->bReplace && !FindFree(szPath))
         dwError = ERROR_FILE_EXISTS;
      else
         dwError = SaveOne(pSave, pWaiter, ppFtp, NetTreeName(pTree, i), szPath);
      if (NetWebIsRefused(dwError)) {
         (*pcLeft)++;
         dwError = NO_ERROR;
      }
   }
   return dwError;
}

static DWORD
SaveFolder(SAVE *pSave, const NETWAITER *pWaiter)
{
   NETFTPPUT *pFtp = NULL;
   NETTREE *pTree = NULL;
   DWORD dwError = NetFtpIs(pSave->szUrl) ? NetFtpBegin(pWaiter, pSave->szUrl, &pFtp) : NO_ERROR;
   INT cLeft = 0;
   BOOL bSizes = FALSE;

   if (!dwError)
      dwError = NetFetchRead(pWaiter, pSave->szUrl, pSave->szPath, pFtp, &pTree, &cLeft, &bSizes);
   if (!dwError) {
      pSave->progress.cbAll = bSizes ? pTree->cbAll : 0;
      InterlockedExchangePointer((PVOID volatile *)&pSave->pTree, pTree);
      dwError = SaveTree(pSave, pWaiter, &pFtp, pTree, &cLeft);
   }
   if (pFtp)
      NetFtpEnd(pFtp);
   return !dwError && cLeft ? NETERROR_LEFT | (DWORD)min(cLeft, 0xFFFF) : dwError;
}

static DWORD
Work(NETPROGRESS *pWork)
{
   SAVE *pSave = (SAVE *)pWork;
   NETWAITER waiter;

   if (pWork->bStopped)
      return ERROR_CANCELLED;
   waiter.hwnd = pWork->hwnd;
   waiter.pnNow = &pWork->bStopped;
   waiter.nJob = FALSE;
   return IsFolder(pSave) ? SaveFolder(pSave, &waiter) : SaveOne(pSave, &waiter, NULL, pSave->szUrl, pSave->szPath);
}

static VOID
Free(NETPROGRESS *pWork)
{
   NetTreeFree(((SAVE *)pWork)->pTree);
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
   const SAVE *pSave = (const SAVE *)pWork;
   const NETTREE *pTree = pSave->pTree;
   WCHAR szFormat[128];
   BOOL bMany = pTree && pTree->cFiles > 1;

   LoadString(hAppInstance, bMany ? IDS_NET_SAVINGOF : IsFolder(pSave) && !pTree ? IDS_NET_READING : IDS_NET_SAVING,
      szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, pTree ? PathFindFileNameW(NetTreePath(pTree, pSave->iNow)) : pSave->szName,
      max(pSave->nFile, 1), pTree ? pTree->cFiles : 0);
}

/* The path for it in this folder, if one that is there may go. *pbReplace: there is one. */
static DWORD
PathIn(HWND hwnd, LPCWSTR pszFolder, LPCWSTR pszName, BOOL bFolder, LPWSTR pszPath, BOOL *pbReplace)
{
   DWORD dwAttributes;
   WCHAR szFormat[128], sz[NETPROGRESS_CCH], szHead[64];
   INT cch = lstrlenW(pszFolder);

   if (cch + lstrlenW(pszName) + 2 > PATH_CCH)
      return ERROR_FILENAME_EXCED_RANGE;
   wnsprintfW(pszPath, PATH_CCH, cch && pszFolder[cch - 1] == L'\\' ? L"%s%s" : L"%s\\%s", pszFolder, pszName);
   dwAttributes = GetFileAttributesW(pszPath);
   if (dwAttributes == INVALID_FILE_ATTRIBUTES)
      return NO_ERROR;
   if (bFolder != ((dwAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0))
      return ERROR_ALREADY_EXISTS;
   *pbReplace = TRUE;
   LoadString(hAppInstance, bFolder ? IDS_NET_MERGE : IDS_NET_REPLACE, szFormat, COUNTOF(szFormat));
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
   WCHAR szName[NETTITLE_CCH], szFolder[MAX_PATH];
   DWORD dwError = NO_ERROR;

   if (!pSave)
      return ERROR_NOT_ENOUGH_MEMORY;
   pSave->progress.pfnWork = Work;
   pSave->progress.pfnTitle = Title;
   pSave->progress.pfnStopped = Stopped;
   pSave->progress.pfnFree = Free;
   lstrcpynW(pSave->szUrl, pszUrl, COUNTOF(pSave->szUrl));
   lstrcpynW(pSave->szName, pszName, COUNTOF(pSave->szName));
   lstrcpynW(szName, pszName, COUNTOF(szName));
   SafeName_Make(szName, COUNTOF(szName));
   if (!pszFolder && IsFolder(pSave)) {
      dwError = NetFileAskFolder(hwnd, pszName, szFolder);
      pszFolder = szFolder;
   }
   if (dwError)
      ;
   else if (pszFolder)
      dwError = PathIn(hwnd, pszFolder, szName, IsFolder(pSave), pSave->szPath, &pSave->bReplace);
   else {
      lstrcpynW(pSave->szPath, szName, COUNTOF(pSave->szPath));
      dwError = NetFileAskWhere(hwnd, pSave->szPath, COUNTOF(pSave->szPath));
   }
   if (dwError) {
      NetProgressFree(&pSave->progress);
      return dwError;
   }
   *ppWork = &pSave->progress;
   return NO_ERROR;
}
