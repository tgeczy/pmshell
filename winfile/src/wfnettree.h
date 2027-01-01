/********************************************************************

   wfnettree.h

   Files and folders with all that is in them, before they go to a server or
   come from one.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

typedef struct {
   BOOL bFolder;
   BOOL bChosen;                 /* the user has chosen it; the others are in one of those */
   DWORD ichPath, ichName;       /* in pszText */
   ULONGLONG cb;
} NETTREEITEM;

typedef struct {
   NETTREEITEM *pItems;          /* a folder comes before what is in it */
   INT c, cRoom, cFiles;
   ULONGLONG cbAll;
   LPWSTR pszText;
   DWORD cch, cchRoom;
} NETTREE;

#define NetTreePath(pTree, i)    ((LPCWSTR)(pTree)->pszText + (pTree)->pItems[i].ichPath)
#define NetTreeName(pTree, i)    ((LPCWSTR)(pTree)->pszText + (pTree)->pItems[i].ichName)   /* "Songs/One/a.mp3", or an
                                                                                               address if it comes */

/* One more at the end; begin with a tree that is all zero. pszPath and pszName may not be in the tree. 0 or an error. */
DWORD NetTreeAdd(NETTREE *pTree, BOOL bFolder, BOOL bChosen, ULONGLONG cb, LPCWSTR pszPath, LPCWSTR pszName);

/* pszPaths are paths, each with a zero at its end and one more at the end of all. Links to other folders are left out:
   they may go round in a circle. 0 or an error, ERROR_CANCELLED when *pbStop is set; *ppTree is for NetTreeFree. */
DWORD NetTreeRead(LPCWSTR pszPaths, const volatile LONG *pbStop, NETTREE **ppTree);
VOID NetTreeFree(NETTREE *pTree);
