/********************************************************************

   wfshow.c

   "Show in folder": what is asked for is selected.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfa11y.h"
#include "wfshow.h"

#include "../../src/apps/standin.h"

#include <shlwapi.h>

/* In wfdir.c. */
INT DirFindIndex(HWND hwndLB, LPXDTALINK lpStart, LPWSTR lpszFile);

/* Whoever asks gives up after 20 seconds. */
#define WAIT_LONGEST    21000

/* More than one file comes one by one. */
#define WAIT_NEXT       150

#define TIMER_LONGEST   1
#define TIMER_NEXT      2

#define NAMES_CCH       32000

/* Windows has two ways to write down where a folder is, and finds us only under the one that was used. */
#define PLACES_MAX      2

typedef struct _PLACE {
   STANDIN          standin;                /* first: from it the place is known */
   LPITEMIDLIST     pidl;
   LONG             lPending;
   LONG             lCookie;
   BOOL             bPending;
   BOOL             bRegistered;
} PLACE;

static PLACE    aPlaces[PLACES_MAX];
static HWND     hwndStand;
static HANDLE   hThreadShow;
static DWORD    dwThreadShow;
static WCHAR    szShown[MAXPATHLEN];
static LPWSTR   pszCollected;            /* by the thread that stands in */
static LPWSTR   pszNames;                /* for the one that has the windows */

static UINT
GetShowMessage(VOID)
{
   static UINT uMsg;

   if (!uMsg)
      uMsg = RegisterWindowMessage(L"PMShellShowInFolder");
   return uMsg;
}

static VOID
GiveNames(LPWSTR psz)
{
   LPWSTR pszOld = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, psz);

   if (pszOld)
      LocalFree(pszOld);

   /* Without a window yet, they are taken when the list is filled. */
   if (hwndFrame)
      PostMessage(hwndFrame, GetShowMessage(), 0, 0);
}

/* No name can have a quote in it. */
static VOID
AddName(LPWSTR *ppszNames, LPCWSTR pszName)
{
   INT cch;

   if (!*ppszNames)
      *ppszNames = (LPWSTR)LocalAlloc(LPTR, NAMES_CCH * sizeof(WCHAR));
   if (!*ppszNames)
      return;

   cch = lstrlen(*ppszNames);
   if (cch + lstrlen(pszName) + 4 < NAMES_CCH)
      wsprintf(*ppszNames + cch, cch ? L" \"%s\"" : L"\"%s\"", pszName);
}

/*--------------------------------------------------------------------------*/
/* The list of folder windows. */
/*--------------------------------------------------------------------------*/

static VOID
OnSelected(STANDIN *ps, LPCITEMIDLIST pidlItem)
{
   LPITEMIDLIST pidl = ILCombine(((PLACE *)ps)->pidl, pidlItem);
   WCHAR szPath[MAXPATHLEN];

   if (pidl && SHGetPathFromIDList(pidl, szPath))
      AddName(&pszCollected, PathFindFileName(szPath));
   ILFree(pidl);

   SetTimer(hwndStand, TIMER_NEXT, WAIT_NEXT, NULL);
}

static BOOL
MakePlace(VARIANT *pv, LPCITEMIDLIST pidl)
{
   UINT cb = ILGetSize(pidl);
   SAFEARRAY *psa = SafeArrayCreateVector(VT_UI1, 0, cb);

   VariantInit(pv);
   if (!psa)
      return FALSE;

   CopyMemory(psa->pvData, pidl, cb);
   V_VT(pv) = VT_ARRAY | VT_UI1;
   V_ARRAY(pv) = psa;
   return TRUE;
}

/* The one that opens the folder is waited for only if it is on the list as coming, and then as there. */
static VOID
StandIn(IShellWindows *psw, PLACE *ps)
{
   VARIANT vPlace, vEmpty;

   StandIn_Init(&ps->standin, hwndStand, OnSelected);

   VariantInit(&vEmpty);
   if (!MakePlace(&vPlace, ps->pidl))
      return;

   ps->bPending = SUCCEEDED(IShellWindows_RegisterPending(psw, GetCurrentThreadId(), &vPlace, &vEmpty, SWC_BROWSER,
      &ps->lPending));
   ps->bRegistered = SUCCEEDED(IShellWindows_Register(psw, StandIn_GetDispatch(&ps->standin), HandleToLong(hwndStand), SWC_BROWSER,
      &ps->lCookie));
   if (ps->bRegistered)
      IShellWindows_OnNavigate(psw, ps->lCookie, &vPlace);
   VariantClear(&vPlace);
}

static VOID
StandOut(IShellWindows *psw, PLACE *ps)
{
   if (ps->bRegistered)
      IShellWindows_Revoke(psw, ps->lCookie);
   if (ps->bPending && !(ps->bRegistered && ps->lPending == ps->lCookie))
      IShellWindows_Revoke(psw, ps->lPending);
   if (ps->bRegistered)
      CoDisconnectObject((IUnknown *)StandIn_GetDispatch(&ps->standin), 0);
   ILFree(ps->pidl);
}

static INT
FindPlaces(VOID)
{
   IShellFolder *psf;
   INT c = 0;

   if (SUCCEEDED(SHParseDisplayName(szShown, NULL, &aPlaces[c].pidl, 0, NULL)) && aPlaces[c].pidl)
      c++;

   if (SUCCEEDED(SHGetDesktopFolder(&psf))) {
      if (SUCCEEDED(IShellFolder_ParseDisplayName(psf, NULL, NULL, szShown, NULL, &aPlaces[c].pidl, NULL)) &&
          aPlaces[c].pidl) {
         if (c > 0 && ILGetSize(aPlaces[0].pidl) == ILGetSize(aPlaces[c].pidl) &&
             !memcmp(aPlaces[0].pidl, aPlaces[c].pidl, ILGetSize(aPlaces[c].pidl)))
            ILFree(aPlaces[c].pidl);
         else
            c++;
      }
      IShellFolder_Release(psf);
   }

   return c;
}

static DWORD WINAPI
ShowThread(LPVOID pv)
{
   IShellWindows *psw;
   MSG msg;
   INT c, i;

   (void)pv;

   if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
      return 0;

   /* Windows 7 has the list only while Explorer runs. */
   if (SUCCEEDED(CoCreateInstance(&CLSID_ShellWindows, NULL, CLSCTX_ALL, &IID_IShellWindows, (void **)&psw))) {
      hwndStand = CreateWindow(L"STATIC", NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, hAppInstance, NULL);
      c = hwndStand ? FindPlaces() : 0;
      for (i = 0; i < c; i++)
         StandIn(psw, &aPlaces[i]);

      if (c)
         SetTimer(hwndStand, TIMER_LONGEST, WAIT_LONGEST, NULL);
      while (c && GetMessage(&msg, NULL, 0, 0) > 0) {
         if (msg.message == WM_TIMER && msg.hwnd == hwndStand)
            break;
         DispatchMessage(&msg);
      }

      for (i = 0; i < c; i++)
         StandOut(psw, &aPlaces[i]);
      if (hwndStand)
         DestroyWindow(hwndStand);
      IShellWindows_Release(psw);
   }

   if (pszCollected)
      GiveNames(pszCollected);
   pszCollected = NULL;

   CoUninitialize();
   return 0;
}

/* FALSE if there is one that has not ended in that time. */
static BOOL
EndThread(DWORD dwWait)
{
   if (!hThreadShow)
      return TRUE;

   PostThreadMessage(dwThreadShow, WM_QUIT, 0, 0);
   if (WaitForSingleObject(hThreadShow, dwWait) != WAIT_OBJECT_0)
      return FALSE;
   CloseHandle(hThreadShow);
   hThreadShow = NULL;
   return TRUE;
}

VOID
ShowBegin(LPCWSTR pszFolder)
{
   /* It may be the second time, see wfonce.h. What the thread before still uses is not touched. */
   if (!EndThread(500))
      return;
   ZeroMemory(aPlaces, sizeof(aPlaces));
   lstrcpyn(szShown, pszFolder, COUNTOF(szShown));
   hThreadShow = CreateThread(NULL, 0, ShowThread, NULL, 0, &dwThreadShow);
}

VOID
ShowBeginFile(LPWSTR pszPath)
{
   LPWSTR psz = NULL;

   PathRemoveBackslash(pszPath);
   AddName(&psz, PathFindFileName(pszPath));
   PathRemoveFileSpec(pszPath);
   if (psz)
      GiveNames(psz);
}

/*--------------------------------------------------------------------------*/
/* In our own window. */
/*--------------------------------------------------------------------------*/

static BOOL
SelectNames(HWND hwndLB, LPXDTALINK lpStart, LPWSTR psz)
{
   WCHAR szName[MAXPATHLEN];
   INT iFirst = -1;
   INT i;

   while ((psz = GetNextFile(psz, szName, COUNTOF(szName))) != NULL) {
      i = DirFindIndex(hwndLB, lpStart, szName);
      if (i < 0)
         continue;

      if (iFirst < 0) {
         iFirst = i;
         SendMessage(hwndLB, LB_SETSEL, FALSE, -1);
      }
      A11ySelectQuietly(hwndLB, i);
   }

   if (iFirst < 0)
      return FALSE;

   SendMessage(hwndLB, LB_SETANCHORINDEX, iFirst, 0L);
   SendMessage(hwndLB, LB_SETCARETINDEX, iFirst, 0L);
   SetFocus(hwndLB);
   return TRUE;
}

BOOL
ShowSelect(HWND hwndLB, LPXDTALINK lpStart)
{
   LPWSTR pszAll = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, NULL);
   BOOL bFound;

   if (!pszAll)
      return FALSE;

   bFound = SelectNames(hwndLB, lpStart, pszAll);
   LocalFree(pszAll);
   return bFound;
}

/* The list may be there already when the program says which file it means. If not, ShowSelect is called as it is filled. */
BOOL
ShowOnMessage(UINT uMsg)
{
   HWND hwnd, hwndDir;
   LPXDTALINK lpStart;
   LPWSTR pszAll;

   if (uMsg < 0xC000 || uMsg != GetShowMessage())
      return FALSE;

   hwnd = (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
   hwndDir = hwnd ? HasDirWindow(hwnd) : NULL;
   lpStart = hwndDir ? (LPXDTALINK)GetWindowLongPtr(hwndDir, GWL_HDTA) : NULL;
   if (!lpStart || (pszAll = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, NULL)) == NULL)
      return TRUE;

   if (SelectNames(GetDlgItem(hwndDir, IDCW_LISTBOX), lpStart, pszAll))
      LocalFree(pszAll);
   else {
      /* It may be new, in a folder that has been open for a while: read afresh, and then select it. */
      pszAll = (LPWSTR)InterlockedExchangePointer((PVOID *)&pszNames, pszAll);
      if (pszAll)
         LocalFree(pszAll);
      SendMessage(hwndFrame, WM_COMMAND, GET_WM_COMMAND_MPS(IDM_REFRESH, 0, 0));
   }
   return TRUE;
}

/* On the list, a window that is gone would be found by the next one that asks. */
VOID
ShowEnd(VOID)
{
   EndThread(2000);
}
