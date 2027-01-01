/********************************************************************

   wfback.c

   The folders a window was in before: see wfback.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfback.h"

#define STEPS_MAX 32

typedef struct _BACK {
   struct _BACK *pNext;
   HWND hwnd;
   INT cSteps;
   INT iNow;
   LPWSTR apszFolder[STEPS_MAX];
} BACK, *PBACK;

static const WCHAR c_szProp[] = L"PMShellBack";
static PBACK s_pFirst;

static VOID
ForgetFrom(PBACK pBack, INT iStep)
{
   while (pBack->cSteps > iStep)
      LocalFree(pBack->apszFolder[--pBack->cSteps]);
}

/* Windows gives the number of a closed window to another one some day; its mark it does not keep. */
static VOID
ForgetClosed(VOID)
{
   PBACK *ppBack = &s_pFirst;

   while (*ppBack) {
      PBACK pBack = *ppBack;

      if (GetProp(pBack->hwnd, c_szProp) == (HANDLE)pBack) {
         ppBack = &pBack->pNext;
         continue;
      }
      *ppBack = pBack->pNext;
      ForgetFrom(pBack, 0);
      LocalFree(pBack);
   }
}

static PBACK
Find(HWND hwnd)
{
   PBACK pBack = (PBACK)GetProp(hwnd, c_szProp);

   if (pBack)
      return pBack;

   ForgetClosed();
   pBack = (PBACK)LocalAlloc(LPTR, sizeof(*pBack));
   if (!pBack)
      return NULL;
   if (!SetProp(hwnd, c_szProp, (HANDLE)pBack)) {
      LocalFree(pBack);
      return NULL;
   }
   pBack->hwnd = hwnd;
   pBack->pNext = s_pFirst;
   s_pFirst = pBack;
   return pBack;
}

VOID
BackNote(HWND hwnd, LPCWSTR pszSpec)
{
   WCHAR szFolder[2 * MAXPATHLEN];
   LPWSTR pszFolder;
   PBACK pBack;

   if (hwnd == hwndSearch)
      return;

   pBack = Find(hwnd);
   StrNCpy(szFolder, pszSpec, COUNTOF(szFolder) - 1);
   szFolder[COUNTOF(szFolder) - 1] = CHAR_NULL;
   StripFilespec(szFolder);
   if (!pBack || (pBack->cSteps && lstrcmpi(pBack->apszFolder[pBack->iNow], szFolder) == 0))
      return;

   pszFolder = StrDup(szFolder);
   if (!pszFolder)
      return;

   /* What lay ahead is no longer there, and at the end the oldest makes room. */
   if (pBack->cSteps)
      ForgetFrom(pBack, pBack->iNow + 1);
   if (pBack->cSteps == STEPS_MAX) {
      LocalFree(pBack->apszFolder[0]);
      MoveMemory(pBack->apszFolder, pBack->apszFolder + 1, (STEPS_MAX - 1) * sizeof(LPWSTR));
      pBack->cSteps--;
   }
   pBack->iNow = pBack->cSteps;
   pBack->apszFolder[pBack->cSteps++] = pszFolder;
}

VOID
BackGo(HWND hwnd, BOOL bForward)
{
   PBACK pBack = (PBACK)GetProp(hwnd, c_szProp);
   WCHAR szFolder[2 * MAXPATHLEN], szRoot[2 * MAXPATHLEN], szGone[2 * MAXPATHLEN] = L"";
   INT iStep;

   /* One that has been deleted since is passed over. */
   if (pBack) {
      for (iStep = pBack->iNow + (bForward ? 1 : -1); iStep >= 0 && iStep < pBack->cSteps; iStep += bForward ? 1 : -1) {
         /* A server that is gone is waited for once, and not for each folder on it. */
         lstrcpyn(szRoot, pBack->apszFolder[iStep], COUNTOF(szRoot));
         PathStripToRoot(szRoot);
         if (szGone[0] && lstrcmpi(szRoot, szGone) == 0)
            continue;
         if (!PathIsDirectory(pBack->apszFolder[iStep])) {
            if (!PathIsDirectory(szRoot))
               lstrcpy(szGone, szRoot);
            continue;
         }
         pBack->iNow = iStep;
         lstrcpy(szFolder, pBack->apszFolder[iStep]);
         SetCurrentPathOfWindow(szFolder);
         return;
      }
   }
   MessageBeep(0);
}
