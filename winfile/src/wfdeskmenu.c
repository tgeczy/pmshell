/********************************************************************

   wfdeskmenu.c

   The menu of the empty spot of the desktop.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "wfdeskmenu.h"
#include "wfmenu.h"

#include <shlobj.h>
#include <shlwapi.h>

#define STAY_MS   4000     /* for what goes on after the choice: some entries start their program only then */

static const WCHAR c_szTitle[] = L"Desktop Menu";
static const WCHAR c_szNothing[] = L"Windows has nothing in the menu of the desktop.";

/* "/desktopmenu 120 -40" */
static BOOL
ReadPlace(LPCWSTR psz, POINT *ppt)
{
   INT cch = COUNTOF(DESKMENU_SWITCH) - 1;

   while (*psz == CHAR_SPACE)
      psz++;
   if (StrCmpNIW(psz, DESKMENU_SWITCH, cch) != 0 || (psz[cch] != CHAR_NULL && psz[cch] != CHAR_SPACE))
      return FALSE;

   psz += cch;
   while (*psz == CHAR_SPACE)
      psz++;
   ppt->x = StrToIntW(psz);
   while (*psz != CHAR_NULL && *psz != CHAR_SPACE)
      psz++;
   while (*psz == CHAR_SPACE)
      psz++;
   ppt->y = StrToIntW(psz);
   return TRUE;
}

static BOOL CALLBACK
FindOurWindow(HWND hwnd, LPARAM lParam)
{
   DWORD idProcess;

   GetWindowThreadProcessId(hwnd, &idProcess);
   if (idProcess != GetCurrentProcessId() || !IsWindowVisible(hwnd))
      return TRUE;
   *(BOOL *)lParam = TRUE;
   return FALSE;
}

/* As long as something that was chosen has a window here, and a moment more. */
static VOID
StayForIt(VOID)
{
   DWORD dwSince = GetTickCount();

   while (GetTickCount() - dwSince < STAY_MS)
   {
      BOOL fOpen = FALSE;
      MSG msg;

      MsgWaitForMultipleObjects(0, NULL, FALSE, 200, QS_ALLINPUT);
      while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
      {
         TranslateMessage(&msg);
         DispatchMessage(&msg);
      }
      EnumWindows(FindOurWindow, (LPARAM)&fOpen);
      if (fOpen)
         dwSince = GetTickCount();
   }
}

BOOL
DeskMenuRun(HINSTANCE hInst)
{
   IShellFolder *pDesktop;
   IContextMenu *pMenu = NULL;
   BOOL fEmpty = TRUE;
   POINT pt;

   /* Not with pszNextComponent: that one cuts the line in two, and File Manager has to read it after this. */
   if (!ReadPlace(PathGetArgsW(GetCommandLineW()), &pt))
      return FALSE;

   hAppInstance = hInst;
   if (FAILED(OleInitialize(NULL)))
      return TRUE;
   InitCommonControls();

   if (SUCCEEDED(SHGetDesktopFolder(&pDesktop)))
   {
      if (FAILED(IShellFolder_CreateViewObject(pDesktop, NULL, &IID_IContextMenu, (void **)&pMenu)))
         pMenu = NULL;
      IShellFolder_Release(pDesktop);
   }

   if (pMenu != NULL && MenuTrackOther(pMenu, c_szTitle, pt.x, pt.y, &fEmpty))
      StayForIt();
   if (fEmpty)
      MessageBox(NULL, c_szNothing, c_szTitle, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);

   OleUninitialize();
   return TRUE;
}
