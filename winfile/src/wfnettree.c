/********************************************************************

   wfnettree.c

   Files and folders with all that is in them: see wfnettree.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnettree.h"

#include <shlwapi.h>

#define TREE_CCH        1024

typedef struct {
   NETTREE *pTree;
   const volatile LONG *pbStop;
   WCHAR szPath[TREE_CCH];
   WCHAR szName[TREE_CCH];
} READER;

/* *ppv has room for *pcRoom things of cbOne; makes it at least cNeed. What is there stays. */
static BOOL
MakeRoom(VOID **ppv, DWORD *pcRoom, DWORD cNeed, DWORD cbOne)
{
   DWORD cRoom = max(*pcRoom, 64);
   VOID *pv;

   if (cNeed <= *pcRoom)
      return TRUE;
   while (cRoom < cNeed) {
      if (cRoom > 0x40000000 / cbOne)
         return FALSE;
      cRoom *= 2;
   }
   pv = LocalAlloc(LMEM_FIXED, (SIZE_T)cRoom * cbOne);
   if (!pv)
      return FALSE;
   if (*ppv)
      CopyMemory(pv, *ppv, (SIZE_T)*pcRoom * cbOne);
   LocalFree(*ppv);
   *ppv = pv;
   *pcRoom = cRoom;
   return TRUE;
}

DWORD
NetTreeAdd(NETTREE *pTree, BOOL bFolder, BOOL bChosen, ULONGLONG cb, LPCWSTR pszPath, LPCWSTR pszName)
{
   DWORD cchPath = lstrlenW(pszPath) + 1, cchName = lstrlenW(pszName) + 1;
   NETTREEITEM *pItem;

   if (!MakeRoom((VOID **)&pTree->pItems, (DWORD *)&pTree->cRoom, pTree->c + 1, sizeof(*pItem)) ||
      !MakeRoom((VOID **)&pTree->pszText, &pTree->cchRoom, pTree->cch + cchPath + cchName, sizeof(WCHAR)))
      return ERROR_NOT_ENOUGH_MEMORY;
   pItem = &pTree->pItems[pTree->c++];
   pItem->bFolder = bFolder;
   pItem->bChosen = bChosen;
   pItem->cb = bFolder ? 0 : cb;
   pItem->ichPath = pTree->cch;
   pItem->ichName = pTree->cch + cchPath;
   CopyMemory(pTree->pszText + pItem->ichPath, pszPath, cchPath * sizeof(WCHAR));
   CopyMemory(pTree->pszText + pItem->ichName, pszName, cchName * sizeof(WCHAR));
   pTree->cch += cchPath + cchName;
   if (!bFolder) {
      pTree->cFiles++;
      pTree->cbAll += cb;
   }
   return NO_ERROR;
}

/* What szPath and szName are now. */
static DWORD
Add(const READER *pReader, BOOL bFolder, BOOL bChosen, ULONGLONG cb)
{
   return NetTreeAdd(pReader->pTree, bFolder, bChosen, cb, pReader->szPath, pReader->szName);
}

/* One step further down, and FALSE if it does not fit. */
static BOOL
Append(LPWSTR psz, WCHAR chBetween, LPCWSTR pszName)
{
   INT cch = lstrlenW(psz);

   if (cch + lstrlenW(pszName) + 2 > TREE_CCH)
      return FALSE;
   if (cch && psz[cch - 1] != chBetween)
      psz[cch++] = chBetween;
   lstrcpyW(psz + cch, pszName);
   return TRUE;
}

static BOOL
IsLink(const WIN32_FIND_DATAW *pfd)
{
   return (pfd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(pfd->dwReserved0);
}

static DWORD
ReadFolder(READER *pReader)
{
   INT cchPath = lstrlenW(pReader->szPath), cchName = lstrlenW(pReader->szName);
   WIN32_FIND_DATAW fd;
   HANDLE hFind;
   DWORD dwError = NO_ERROR;
   BOOL bFolder;

   if (!Append(pReader->szPath, L'\\', L"*"))
      return ERROR_FILENAME_EXCED_RANGE;
   hFind = FindFirstFileW(pReader->szPath, &fd);
   pReader->szPath[cchPath] = CHAR_NULL;
   if (hFind == INVALID_HANDLE_VALUE)
      return GetLastError() == ERROR_FILE_NOT_FOUND ? NO_ERROR : GetLastError();
   do {
      bFolder = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
      if (*pReader->pbStop)
         dwError = ERROR_CANCELLED;
      else if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..") || (bFolder && IsLink(&fd)))
         continue;
      else if (!Append(pReader->szPath, L'\\', fd.cFileName) || !Append(pReader->szName, L'/', fd.cFileName))
         dwError = ERROR_FILENAME_EXCED_RANGE;
      else
         dwError = Add(pReader, bFolder, FALSE, ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow);
      if (!dwError && bFolder)
         dwError = ReadFolder(pReader);
      pReader->szPath[cchPath] = CHAR_NULL;
      pReader->szName[cchName] = CHAR_NULL;
   } while (!dwError && FindNextFileW(hFind, &fd));
   if (!dwError && GetLastError() != ERROR_NO_MORE_FILES)
      dwError = GetLastError();
   FindClose(hFind);
   return dwError;
}

DWORD
NetTreeRead(LPCWSTR pszPaths, const volatile LONG *pbStop, NETTREE **ppTree)
{
   WIN32_FILE_ATTRIBUTE_DATA fad;
   READER *pReader = LocalAlloc(LPTR, sizeof(*pReader));
   NETTREE *pTree = LocalAlloc(LPTR, sizeof(*pTree));
   DWORD dwError = pReader && pTree ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
   BOOL bFolder;

   for (; !dwError && *pszPaths; pszPaths += lstrlenW(pszPaths) + 1) {
      pReader->pTree = pTree;
      pReader->pbStop = pbStop;
      pReader->szPath[0] = pReader->szName[0] = CHAR_NULL;
      if (!Append(pReader->szPath, CHAR_NULL, pszPaths) ||
         !Append(pReader->szName, CHAR_NULL, PathFindFileNameW(pszPaths)))
         dwError = ERROR_FILENAME_EXCED_RANGE;
      else if (!GetFileAttributesExW(pszPaths, GetFileExInfoStandard, &fad))
         dwError = GetLastError();
      else {
         bFolder = (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
         /* A whole drive has no name to give a folder there. */
         dwError = StrPBrkW(pReader->szName, L"\\/:") ? ERROR_INVALID_NAME :
            Add(pReader, bFolder, TRUE, ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow);
         if (!dwError && bFolder)
            dwError = ReadFolder(pReader);
      }
   }
   LocalFree(pReader);
   if (dwError)
      NetTreeFree(pTree);
   else
      *ppTree = pTree;
   return dwError;
}

VOID
NetTreeFree(NETTREE *pTree)
{
   if (!pTree)
      return;
   LocalFree(pTree->pItems);
   LocalFree(pTree->pszText);
   LocalFree(pTree);
}
