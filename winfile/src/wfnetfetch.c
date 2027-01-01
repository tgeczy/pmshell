/********************************************************************

   wfnetfetch.c

   What is in a folder of a server: see wfnetfetch.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetfetch.h"

#include <shlwapi.h>

#define PART_CCH        16                   /* ".%08lx.part": see wfnetsave.c */
#define PATH_MOST       (MAX_PATH - PART_CCH)
#define ITEMS_MAX       200000               /* a server can think up as many as it likes */
#define DEPTH_MAX       40                   /* a link on the server may lead back to where it is */

static BOOL
IsDevice(LPCWSTR psz)
{
   static const LPCWSTR c_apsz[] = { L"CON", L"PRN", L"AUX", L"NUL", L"CONIN$", L"CONOUT$", L"CLOCK$" };
   INT i, cch = StrCSpnW(psz, L". ");

   for (i = 0; i < (INT)COUNTOF(c_apsz); i++)
      if (cch == lstrlenW(c_apsz[i]) && StrCmpNIW(psz, c_apsz[i], cch) == 0)
         return TRUE;
   return cch == 4 && (StrCmpNIW(psz, L"COM", 3) == 0 || StrCmpNIW(psz, L"LPT", 3) == 0);
}

VOID
NetFetchName(LPWSTR pszName)
{
   LPWSTR psz;
   INT cch, cchName = lstrlenW(pszName);

   for (psz = pszName; *psz; psz++)
      if (*psz < L' ' || StrChrW(L"\\/:*?\"<>|", *psz))
         *psz = L'_';
   /* Windows drops these at the end; "." and ".." are nothing but them. */
   for (cch = cchName; cch && (pszName[cch - 1] == L'.' || pszName[cch - 1] == L' '); cch--)
      pszName[cch - 1] = L'_';
   if (IsDevice(pszName) && cchName < NETTITLE_CCH - 1) {
      MoveMemory(pszName + 1, pszName, (cchName + 1) * sizeof(WCHAR));
      pszName[0] = L'_';
   }
}

static INT
DepthOf(LPCWSTR pszPath)
{
   INT n = 0;

   for (; *pszPath; pszPath++)
      n += *pszPath == L'\\';
   return n;
}

/* One that is called like the one before it, but for upper and lower case, gets a number. */
static BOOL
PathFor(const NETTREE *pTree, LPCWSTR pszFolder, LPCWSTR pszName, LPWSTR pszPath)
{
   WCHAR szName[NETTITLE_CCH], szType[NETTITLE_CCH], szEnd[16] = L"";
   LPWSTR pszDot;
   INT n, i;

   for (n = 2;; n++) {
      lstrcpynW(szName, pszName, COUNTOF(szName));
      NetFetchName(szName);
      pszDot = PathFindExtensionW(szName);
      lstrcpynW(szType, pszDot, COUNTOF(szType));
      if (!szName[0] || lstrlenW(pszFolder) + lstrlenW(szName) + lstrlenW(szEnd) + 2 > PATH_MOST)
         return FALSE;
      *pszDot = CHAR_NULL;
      wnsprintfW(pszPath, MAX_PATH, L"%s\\%s%s%s", pszFolder, szName, szEnd, szType);
      for (i = pTree->c - 1; i > 0 && i > pTree->c - 1 - n; i--)
         if (lstrcmpiW(pszPath, NetTreePath(pTree, i)) == 0)
            break;
      if (i <= 0 || i <= pTree->c - 1 - n)
         return TRUE;
      wnsprintfW(szEnd, COUNTOF(szEnd), L" (%d)", n);
   }
}

static DWORD
AddEntries(NETTREE *pTree, LPCWSTR pszFolder, const NETPAGE *pPage, INT *pcLeft, BOOL *pbSizes)
{
   WCHAR szPath[MAX_PATH];
   DWORD dwError = NO_ERROR;
   INT i;

   for (i = 0; i < pPage->cEntries && !dwError; i++) {
      const NETENTRY *pEntry = &pPage->pEntries[i];

      if (pTree->c >= ITEMS_MAX || !NetWebIs(pEntry->szUrl) || !PathFor(pTree, pszFolder, pEntry->szName, szPath)) {
         (*pcLeft)++;
         continue;
      }
      if (!pEntry->bFolder && pEntry->cb < 0)
         *pbSizes = FALSE;
      dwError = NetTreeAdd(pTree, pEntry->bFolder, FALSE, (ULONGLONG)max(pEntry->cb, 0), szPath, pEntry->szUrl);
   }
   return dwError;
}

DWORD
NetFetchRead(const NETWAITER *pWaiter, LPCWSTR pszUrl, LPCWSTR pszPath, NETFTPPUT *pFtp, NETTREE **ppTree,
   INT *pcLeft, BOOL *pbSizes)
{
   NETTREE *pTree = LocalAlloc(LPTR, sizeof(*pTree));
   NETPAGE *pPage = LocalAlloc(LPTR, sizeof(*pPage));
   WCHAR szFolder[MAX_PATH];
   INT i, nDepth = DepthOf(pszPath) + DEPTH_MAX;
   DWORD dwError = pTree && pPage ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;

   *pcLeft = 0;
   *pbSizes = TRUE;
   if (!dwError && lstrlenW(pszPath) >= PATH_MOST)
      dwError = ERROR_FILENAME_EXCED_RANGE;
   if (!dwError)
      dwError = NetTreeAdd(pTree, TRUE, TRUE, 0, pszPath, pszUrl);

   /* What a folder has in it comes to the end, and has its own turn later. */
   for (i = 0; !dwError && i < pTree->c; i++) {
      if (!pTree->pItems[i].bFolder)
         continue;
      if (!NetWaits(pWaiter)) {
         dwError = ERROR_CANCELLED;
         break;
      }
      lstrcpynW(szFolder, NetTreePath(pTree, i), COUNTOF(szFolder));
      if (DepthOf(szFolder) > nDepth) {
         (*pcLeft)++;
         continue;
      }
      ZeroMemory(pPage, sizeof(*pPage));
      lstrcpynW(pPage->szUrl, NetTreeName(pTree, i), COUNTOF(pPage->szUrl));
      if (pFtp)
         pPage->dwError = NetFtpListNext(pFtp, pPage->szUrl, &pPage->pEntries, &pPage->cEntries);
      else
         NetWebRead(pWaiter, pPage);
      dwError = pPage->dwError;
      /* Sent on to somewhere else: that is not in this folder. */
      if (!dwError && i && StrCmpNIW(pPage->szUrl, NetTreeName(pTree, i), lstrlenW(NetTreeName(pTree, i))) != 0)
         (*pcLeft)++;
      else if (!dwError)
         dwError = AddEntries(pTree, szFolder, pPage, pcLeft, pbSizes);
      else if (i && NetWebIsRefused(dwError)) {
         dwError = NO_ERROR;
         (*pcLeft)++;
      }
      LocalFree(pPage->pEntries);
   }
   LocalFree(pPage);
   if (dwError)
      NetTreeFree(pTree);
   else
      *ppTree = pTree;
   return dwError;
}
