/********************************************************************

   wfsplit.c

   The slider for the width of the tree.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfsplit.h"

#include <commctrl.h>

static HWND s_hwndWindow;

static INT
WidthOf(HWND hwnd)
{
   RECT rc;

   return GetClientRect(hwnd, &rc) ? rc.right : 0;
}

static VOID
SetSplit(HWND hwnd, INT x)
{
   RECT rc;

   if (GetClientRect(hwnd, &rc) && ResizeSplit(hwnd, x))
      SendMessage(hwnd, WM_SIZE, SIZENOMDICRAP, MAKELONG(rc.right, rc.bottom));
}

/*
 * As long as the slider moves both sides stay there: one that goes loses
 * what was open and chosen in it, and may take the keyboard with it.
 */
static VOID
ShowSplit(INT nPercent)
{
   INT cx = WidthOf(s_hwndWindow);
   INT cxLeast = dxDriveBitmap * 2 + 1;

   if (cx > 2 * cxLeast)
      SetSplit(s_hwndWindow, min(max(MulDiv(cx, nPercent, 100), cxLeast), cx - cxLeast));
}

static INT_PTR CALLBACK
SplitDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   HWND hwndBar = GetDlgItem(hDlg, IDC_SPLITBAR);

   UNREFERENCED_PARAMETER(lParam);

   if (uMsg == wHelpMessage) {
      WFHelp(hDlg);
      return TRUE;
   }

   switch (uMsg) {
   case WM_INITDIALOG:
      SendMessage(hwndBar, TBM_SETRANGE, FALSE, MAKELONG(0, 100));
      SendMessage(hwndBar, TBM_SETTICFREQ, 10, 0);
      SendMessage(hwndBar, TBM_SETLINESIZE, 0, 5);
      SendMessage(hwndBar, TBM_SETPAGESIZE, 0, 20);
      SendMessage(hwndBar, TBM_SETPOS, TRUE, MulDiv(GetSplit(s_hwndWindow), 100, max(1, WidthOf(s_hwndWindow))));
      return TRUE;

   case WM_HSCROLL:
      ShowSplit((INT)SendMessage(hwndBar, TBM_GETPOS, 0, 0));
      return TRUE;

   case WM_COMMAND:
      switch (LOWORD(wParam)) {
      case IDOK:
         EndDialog(hDlg, SendMessage(hwndBar, TBM_GETPOS, 0, 0));
         return TRUE;

      case IDCANCEL:
         EndDialog(hDlg, -1);
         return TRUE;
      }
      break;
   }
   return FALSE;
}

VOID
SplitResize(HWND hwnd, INT x, INT y, INT cx, INT cy)
{
   INT cxBefore = WidthOf(hwnd);
   INT xSplit = GetSplit(hwnd);
   BOOL bBoth = HasTreeWindow(hwnd) && HasDirWindow(hwnd) && cxBefore > 0;

   MoveWindow(hwnd, x, y, cx, cy, TRUE);
   if (bBoth && WidthOf(hwnd) != cxBefore)
      SetSplit(hwnd, MulDiv(WidthOf(hwnd), xSplit, cxBefore));
}

VOID
SplitAsk(HWND hwndWindow)
{
   INITCOMMONCONTROLSEX icc;
   INT xBefore, nPercent, cx;

   if (!hwndWindow || hwndWindow == hwndSearch || IsIconic(hwndWindow))
      return;

   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_BAR_CLASSES;
   InitCommonControlsEx(&icc);

   s_hwndWindow = hwndWindow;
   xBefore = GetSplit(hwndWindow);
   nPercent = (INT)DialogBox(hAppInstance, MAKEINTRESOURCE(SPLITDLG), hwndFrame, SplitDlgProc);

   cx = WidthOf(hwndWindow);
   if (nPercent < 0)
      SetSplit(hwndWindow, xBefore);
   else if (nPercent == 0 || nPercent == 100)
      SetSplit(hwndWindow, nPercent ? cx : 0);
}
