/********************************************************************

   wfheads.c

   The headings above the file list: see wfheads.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfheads.h"
#include "wfcolumns.h"

#include <commctrl.h>

/* Newer than Windows XP, which has HDN_BEGINTRACK for it. */
#ifndef HDS_NOSIZING
#define HDS_NOSIZING 0x0800
#endif

#define WORD_CCH     64
#define HEADS_CX     30000       /* wide enough to be moved to the left with the lines */
#define MARK_SIZE    8

static HWND
HeadsOf(HWND hwndList)
{
   return GetDlgItem(hwndList, IDCW_HEADS);
}

static DWORD
ViewOf(HWND hwndList)
{
   return (DWORD)GetWindowLongPtr((HWND)GetWindowLongPtr(hwndList, GWL_LISTPARMS), GWL_VIEW);
}

static HWND
CreateHeads(HWND hwndList)
{
   INITCOMMONCONTROLSEX icc;
   DWORD dwStyle = WS_CHILD | HDS_HORZ | HDS_DRAGDROP | HDS_NOSIZING;
   HWND hwndHeads;

   /* The results of a search have an order of their own: nothing to press there. */
   if (hwndList != hwndSearch)
      dwStyle |= HDS_BUTTONS;

   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_LISTVIEW_CLASSES;
   InitCommonControlsEx(&icc);

   hwndHeads = CreateWindowEx(0, WC_HEADER, NULL, dwStyle, 0, 0, 0, 0, hwndList, (HMENU)IDCW_HEADS, hAppInstance, NULL);
   if (hwndHeads)
      SendMessage(hwndHeads, WM_SETFONT, (WPARAM)hFont, 0L);
   return hwndHeads;
}

VOID
HeadsPlace(HWND hwndList, INT cx, INT cy, INT cxOut)
{
   HWND hwndHeads = HeadsOf(hwndList);
   BOOL bShown = (ViewOf(hwndList) & VIEW_EVERYTHING) != 0;
   INT cyHeads = 0;

   if (bShown && !hwndHeads)
      hwndHeads = CreateHeads(hwndList);

   if (hwndHeads && bShown) {
      WINDOWPOS wpos;
      HDLAYOUT layout;
      RECT rc, rcNow;

      SetRect(&rc, 0, 0, cx, cy);
      layout.prc = &rc;
      layout.pwpos = &wpos;
      if (SendMessage(hwndHeads, HDM_LAYOUT, 0, (LPARAM)&layout))
         cyHeads = min(wpos.cy, cy);

      GetWindowRect(hwndHeads, &rcNow);
      MapWindowPoints(NULL, hwndList, (LPPOINT)&rcNow, 2);
      SetWindowPos(hwndHeads, HWND_TOP, min(rcNow.left, 0), 0, HEADS_CX, cyHeads, SWP_NOACTIVATE | SWP_SHOWWINDOW);
   } else if (hwndHeads) {
      ShowWindow(hwndHeads, SW_HIDE);
   }

   MoveWindow(GetDlgItem(hwndList, IDCW_LISTBOX), -cxOut, cyHeads - cxOut,
      cx + 2 * cxOut, cy - cyHeads + 2 * cxOut, TRUE);
}

/* ---- The mark of the order ---- */

/* A small triangle: the version of the headings that File Manager has knows none. */
static HBITMAP
CreateMark(BOOL bUp)
{
   HDC hdcScreen = GetDC(NULL);
   HDC hdc = CreateCompatibleDC(hdcScreen);
   HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, MARK_SIZE, MARK_SIZE);
   HGDIOBJ hbmBefore = SelectObject(hdc, hbm);
   HGDIOBJ hbrBefore = SelectObject(hdc, GetSysColorBrush(COLOR_BTNTEXT));
   HGDIOBJ hpenBefore = SelectObject(hdc, GetStockObject(NULL_PEN));
   INT y = bUp ? 6 : 2;
   POINT apt[3];
   RECT rc;

   SetRect(&rc, 0, 0, MARK_SIZE, MARK_SIZE);
   FillRect(hdc, &rc, GetSysColorBrush(COLOR_BTNFACE));
   apt[0].x = 0;
   apt[0].y = y;
   apt[1].x = MARK_SIZE;
   apt[1].y = y;
   apt[2].x = MARK_SIZE / 2;
   apt[2].y = bUp ? 1 : 7;
   Polygon(hdc, apt, 3);

   SelectObject(hdc, hpenBefore);
   SelectObject(hdc, hbrBefore);
   SelectObject(hdc, hbmBefore);
   DeleteDC(hdc);
   ReleaseDC(NULL, hdcScreen);
   return hbm;
}

/* Up for the smallest first, as elsewhere in Windows. NULL if it is not sorted by this column. */
static HBITMAP
MarkOf(HWND hwndList, DWORD dwColumn)
{
   static HBITMAP s_hbmUp, s_hbmDown;
   DWORD dwSort = (DWORD)GetWindowLongPtr((HWND)GetWindowLongPtr(hwndList, GWL_LISTPARMS), GWL_SORT);

   if (hwndList == hwndSearch)
      return NULL;
   if (!s_hbmUp) {
      s_hbmUp = CreateMark(TRUE);
      s_hbmDown = CreateMark(FALSE);
   }

   if ((dwColumn == COLUMN_NAME && dwSort == IDD_NAME) || (dwColumn == VIEW_DATE && dwSort == IDD_FDATE))
      return s_hbmUp;
   if ((dwColumn == VIEW_SIZE && dwSort == IDD_SIZE) || (dwColumn == VIEW_DATE && dwSort == IDD_DATE))
      return s_hbmDown;
   return NULL;
}

/* ---- What they say ---- */

INT
HeadsWidth(HDC hdc, DWORD dwColumn)
{
   WCHAR szWord[WORD_CCH];
   SIZE size;

   ColumnsWord(dwColumn, szWord, COUNTOF(szWord));
   return GetTextExtentPoint32(hdc, szWord, lstrlen(szWord), &size) ? size.cx + dxText : 0;
}

VOID
HeadsFill(HWND hwndLB)
{
   HWND hwndList = GetParent(hwndLB);
   HWND hwndHeads = HeadsOf(hwndList);
   DWORD dwView = ViewOf(hwndList);
   DWORD adwColumns[COLUMNS_MAX];
   INT axRight[COLUMNS_MAX];
   INT cColumns = ColumnsShown(dwView, adwColumns);
   INT i, xBorder;
   RECT rc;

   if (!hwndHeads || !cColumns)
      return;
   ColumnsEdges(hwndList, dwView, axRight);

   if ((HFONT)SendMessage(hwndHeads, WM_GETFONT, 0, 0L) != hFont) {
      SendMessage(hwndHeads, WM_SETFONT, (WPARAM)hFont, 0L);
      GetClientRect(hwndList, &rc);
      HeadsPlace(hwndList, rc.right, rc.bottom, hwndList == hwndSearch);
   }

   /* The lines begin inside the border of the list box, if it is seen. */
   xBorder = hwndList == hwndSearch ? 0 : GetSystemMetrics(SM_CXBORDER);

   for (i = (INT)SendMessage(hwndHeads, HDM_GETITEMCOUNT, 0, 0L); i > cColumns; i--)
      SendMessage(hwndHeads, HDM_DELETEITEM, i - 1, 0L);

   for (i = 0; i < cColumns; i++) {
      WCHAR szWord[WORD_CCH];
      HBITMAP hbm = MarkOf(hwndList, adwColumns[i]);
      HDITEM hdi;

      ColumnsWord(adwColumns[i], szWord, COUNTOF(szWord));
      ZeroMemory(&hdi, sizeof(hdi));
      hdi.mask = HDI_TEXT | HDI_WIDTH | HDI_FORMAT | HDI_LPARAM | HDI_BITMAP;
      hdi.pszText = szWord;
      hdi.cxy = i ? axRight[i] - axRight[i - 1] : axRight[0] + xBorder;
      hdi.fmt = HDF_STRING | (adwColumns[i] & VIEW_EVERYTHING ? HDF_RIGHT : HDF_LEFT);
      if (hbm)
         hdi.fmt |= HDF_BITMAP | HDF_BITMAP_ON_RIGHT;
      hdi.hbm = hbm;
      hdi.lParam = (LPARAM)adwColumns[i];

      if (i < SendMessage(hwndHeads, HDM_GETITEMCOUNT, 0, 0L))
         SendMessage(hwndHeads, HDM_SETITEM, i, (LPARAM)&hdi);
      else
         SendMessage(hwndHeads, HDM_INSERTITEM, i, (LPARAM)&hdi);
   }
}

VOID
HeadsFollow(HWND hwndList, INT xLine)
{
   HWND hwndHeads = HeadsOf(hwndList);
   RECT rc;

   if (!hwndHeads || !IsWindowVisible(hwndHeads))
      return;

   GetWindowRect(hwndHeads, &rc);
   MapWindowPoints(NULL, hwndList, (LPPOINT)&rc, 2);
   if (rc.left != xLine)
      SetWindowPos(hwndHeads, NULL, xLine, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* ---- The mouse ---- */

static DWORD
ColumnOfHead(HWND hwndHeads, INT iItem)
{
   HDITEM hdi;

   ZeroMemory(&hdi, sizeof(hdi));
   hdi.mask = HDI_LPARAM;
   return SendMessage(hwndHeads, HDM_GETITEM, iItem, (LPARAM)&hdi) ? (DWORD)hdi.lParam : COLUMN_NAME;
}

/* The commands of the View menu, so that each folder keeps its order and the toolbar shows it. */
static VOID
SortBy(HWND hwndList, DWORD dwColumn)
{
   DWORD dwSort = (DWORD)GetWindowLongPtr((HWND)GetWindowLongPtr(hwndList, GWL_LISTPARMS), GWL_SORT);
   UINT idm;

   switch (dwColumn) {
   case COLUMN_NAME:
      idm = IDM_BYNAME;
      break;
   case VIEW_SIZE:
      idm = IDM_BYSIZE;
      break;
   case VIEW_DATE:
   case VIEW_TIME:
      /* A second time turns it over. */
      idm = dwSort == IDD_DATE ? IDM_BYFDATE : IDM_BYDATE;
      break;
   default:
      return;
   }
   PostMessage(hwndFrame, WM_COMMAND, idm, 0L);
}

static VOID
ShowMenu(VOID)
{
   static const UINT s_aidm[] = { IDM_COLUMNSARRANGE, IDM_COLUMNSUSUAL };
   HMENU hmenuFrame = GetMenu(hwndFrame);
   HMENU hmenu = CreatePopupMenu();
   WCHAR szText[WORD_CCH];
   POINT pt;
   UINT i, idm;

   for (i = 0; i < COUNTOF(s_aidm); i++) {
      if (GetMenuString(hmenuFrame, s_aidm[i], szText, COUNTOF(szText), MF_BYCOMMAND))
         AppendMenu(hmenu, MF_STRING, s_aidm[i], szText);
   }
   ColumnsMenu(hmenu, (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L));

   GetCursorPos(&pt);
   idm = (UINT)TrackPopupMenu(hmenu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwndFrame, NULL);
   DestroyMenu(hmenu);
   if (idm)
      PostMessage(hwndFrame, WM_COMMAND, idm, 0L);
}

LRESULT
HeadsNotify(HWND hwndList, LPARAM lParam)
{
   LPNMHEADER pnm = (LPNMHEADER)lParam;
   HWND hwndHeads = HeadsOf(hwndList);

   if (!hwndHeads || pnm->hdr.hwndFrom != hwndHeads)
      return 0;

   switch (pnm->hdr.code) {
   case HDN_BEGINTRACKA:
   case HDN_BEGINTRACKW:
      /* The columns are as wide as what is in them. */
      return TRUE;

   case HDN_BEGINDRAG:
      /* Only on purpose, and never the name. */
      return !ColumnsAreArranged() || !(ColumnOfHead(hwndHeads, pnm->iItem) & VIEW_EVERYTHING);

   case HDN_ENDDRAG:
      if (pnm->pitem && (pnm->pitem->mask & HDI_ORDER) && pnm->pitem->iOrder >= 0)
         ColumnsMove(ViewOf(hwndList), ColumnOfHead(hwndHeads, pnm->iItem), pnm->pitem->iOrder);
      return TRUE;      /* they are filled anew; the heading itself stays where it was */

   case HDN_ITEMCLICKA:
   case HDN_ITEMCLICKW:
      if (hwndList != hwndSearch && !ColumnsAreArranged())
         SortBy(hwndList, ColumnOfHead(hwndHeads, pnm->iItem));
      return 0;

   case NM_RCLICK:
      ShowMenu();
      return TRUE;
   }
   return 0;
}
