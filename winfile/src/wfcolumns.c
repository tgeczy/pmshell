/********************************************************************

   wfcolumns.c

   The columns of the file list: see wfcolumns.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfcolumns.h"
#include "wfa11y.h"

#include <commctrl.h>

#define SECTION      L"Settings"
#define KEY_ORDER    L"ColumnOrder"
#define TEXT_CCH     128

/* The usual order, and the letter that stands for each in winfile.ini. */
static const struct { DWORD dwColumn; WCHAR ch; UINT ids; } s_aColumns[COLUMNS_MOVABLE] = {
   { VIEW_SIZE,  L'S', IDS_COLUMN_SIZE },
   { VIEW_DATE,  L'D', IDS_COLUMN_DATE },
   { VIEW_TIME,  L'T', IDS_COLUMN_TIME },
   { VIEW_FLAGS, L'A', IDS_COLUMN_ATTRIBUTES },
};

/* Places in s_aColumns, from the left. */
static INT s_aiOrder[COLUMNS_MOVABLE] = { 0, 1, 2, 3 };
static BOOL s_bRead;

/* The list box with the keyboard, and the column it is on there. */
static HWND s_hwndLB;
static DWORD s_dwColumn = COLUMN_NAME;

/* The line that Left or Right was pressed on last, and what is to be told of it. */
static INT s_iTold = -1;
static COLUMNTELL s_tell;

static BOOL s_bArranging;

/* ---- The order ---- */

static VOID
ReadOrder(VOID)
{
   WCHAR szOrder[COLUMNS_MOVABLE + 2];
   INT aiOrder[COLUMNS_MOVABLE];
   UINT uSeen = 0;
   INT i, j;

   s_bRead = TRUE;
   GetPrivateProfileString(SECTION, KEY_ORDER, szNULL, szOrder, COUNTOF(szOrder), szTheINIFile);
   if (lstrlen(szOrder) != COLUMNS_MOVABLE)
      return;

   for (i = 0; i < COLUMNS_MOVABLE; i++) {
      for (j = 0; j < COLUMNS_MOVABLE && s_aColumns[j].ch != szOrder[i]; j++)
         ;
      if (j == COLUMNS_MOVABLE || (uSeen & (1u << j)))
         return;
      uSeen |= 1u << j;
      aiOrder[i] = j;
   }
   CopyMemory(s_aiOrder, aiOrder, sizeof(s_aiOrder));
}

static BOOL
IsUsual(VOID)
{
   INT i;

   for (i = 0; i < COLUMNS_MOVABLE && s_aiOrder[i] == i; i++)
      ;
   return i == COLUMNS_MOVABLE;
}

static VOID
WriteOrder(VOID)
{
   WCHAR szOrder[COLUMNS_MOVABLE + 1];
   INT i;

   for (i = 0; i < COLUMNS_MOVABLE; i++)
      szOrder[i] = s_aColumns[s_aiOrder[i]].ch;
   szOrder[i] = CHAR_NULL;
   WritePrivateProfileString(SECTION, KEY_ORDER, IsUsual() ? NULL : szOrder, szTheINIFile);
}

DWORD
ColumnsAt(INT iPlace)
{
   if (!s_bRead)
      ReadOrder();
   return s_aColumns[s_aiOrder[iPlace]].dwColumn;
}

INT
ColumnsShown(DWORD dwView, DWORD adwColumns[COLUMNS_MAX])
{
   INT cColumns = 0, i;

   if (!(dwView & VIEW_EVERYTHING))
      return 0;

   adwColumns[cColumns++] = COLUMN_NAME;
   if (dwView & VIEW_DOSNAMES)
      adwColumns[cColumns++] = VIEW_DOSNAMES;
   for (i = 0; i < COLUMNS_MOVABLE; i++) {
      if (dwView & ColumnsAt(i))
         adwColumns[cColumns++] = ColumnsAt(i);
   }
   return cColumns;
}

VOID
ColumnsWord(DWORD dwColumn, LPWSTR pszWord, INT cchWord)
{
   UINT ids = dwColumn == VIEW_DOSNAMES ? IDS_COLUMN_DOSNAME : IDS_COLUMN_NAME;
   INT i;

   for (i = 0; i < COLUMNS_MOVABLE; i++) {
      if (s_aColumns[i].dwColumn == dwColumn)
         ids = s_aColumns[i].ids;
   }
   if (!LoadString(hAppInstance, ids, pszWord, cchWord))
      pszWord[0] = CHAR_NULL;
}

/* ---- Where they are ---- */

static DWORD
ViewOf(HWND hwndList)
{
   return (DWORD)GetWindowLongPtr((HWND)GetWindowLongPtr(hwndList, GWL_LISTPARMS), GWL_VIEW);
}

INT
ColumnsEdges(HWND hwndList, DWORD dwView, INT axRight[COLUMNS_MAX])
{
   const WORD *pwTabs = (const WORD *)GetWindowLongPtr(hwndList, GWL_TABARRAY);
   DWORD adwColumns[COLUMNS_MAX];
   INT cColumns = pwTabs ? ColumnsShown(dwView, adwColumns) : 0;
   INT xText = 1 + dxFolder + dyBorderx2 + dyBorder;     /* where DrawItem begins the name */
   INT i;

   /* Between two columns is the width of a letter; the line goes through the middle of it. */
   for (i = 0; i < cColumns; i++)
      axRight[i] = xText + (i ? pwTabs[i - 1] : pwTabs[TAB_NAMEWIDTH]) + dxText / 2;
   return cColumns;
}

static INT
PlaceOf(DWORD dwColumn, const DWORD *pdwColumns, INT cColumns)
{
   INT i;

   for (i = 0; i < cColumns; i++) {
      if (pdwColumns[i] == dwColumn)
         return i;
   }
   return 0;
}

/* The column in a line; the line may lie to the left of what is seen. */
static BOOL
RectOf(HWND hwndList, DWORD dwColumn, const RECT *prcLine, RECT *prc)
{
   DWORD dwView = ViewOf(hwndList);
   DWORD adwColumns[COLUMNS_MAX];
   INT axRight[COLUMNS_MAX];
   INT cColumns = ColumnsShown(dwView, adwColumns);
   INT i = PlaceOf(dwColumn, adwColumns, cColumns);

   if (i == 0 || ColumnsEdges(hwndList, dwView, axRight) != cColumns)
      return FALSE;

   *prc = *prcLine;
   prc->left = prcLine->left + axRight[i - 1];
   prc->right = prcLine->left + axRight[i];
   InflateRect(prc, 0, -1);      /* inside the line that shows the focus */
   return TRUE;
}

/* ---- The one the keyboard is on ---- */

static VOID
PaintLine(HWND hwndLB)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);
   RECT rc;

   if (iItem >= 0 && SendMessage(hwndLB, LB_GETITEMRECT, iItem, (LPARAM)&rc) != LB_ERR)
      InvalidateRect(hwndLB, &rc, TRUE);
}

/* Scrolls sideways until the column can be seen. */
static VOID
ShowColumn(HWND hwndLB)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);
   INT x = 0;
   RECT rcList, rcLine, rc;

   GetClientRect(hwndLB, &rcList);
   if (iItem < 0 || SendMessage(hwndLB, LB_GETITEMRECT, iItem, (LPARAM)&rcLine) == LB_ERR)
      return;

   if (RectOf(GetParent(hwndLB), s_dwColumn, &rcLine, &rc)) {
      x = -rcLine.left;
      if (rc.right > rcList.right)
         x += rc.right - rcList.right;
      if (rc.left - (x + rcLine.left) < 0)
         x = rc.left - rcLine.left;
   }
   if (x != -rcLine.left)
      SendMessage(hwndLB, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, x), 0L);
}

static VOID
Tell(COLUMNTELL tell)
{
   s_iTold = (INT)SendMessage(s_hwndLB, LB_GETCARETINDEX, 0, 0L);
   s_tell = tell;
   ShowColumn(s_hwndLB);
   PaintLine(s_hwndLB);
   A11yLineChanged(s_hwndLB, s_iTold);
}

/* A line of files that has columns, and not "no files" or a folder that is still being read. */
static BOOL
HasLine(HWND hwndLB)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);
   LPXDTA lpxdta = NULL;

   return iItem >= 0 && !GetWindowLongPtr(GetParent(hwndLB), GWL_IERROR) &&
      SendMessage(hwndLB, LB_GETTEXT, iItem, (LPARAM)&lpxdta) != LB_ERR && lpxdta != NULL;
}

static VOID
Walk(INT iStep)
{
   DWORD adwColumns[COLUMNS_MAX];
   INT cColumns = ColumnsShown(ViewOf(GetParent(s_hwndLB)), adwColumns);
   INT iTo = PlaceOf(s_dwColumn, adwColumns, cColumns) + iStep;

   if (iTo >= 0 && iTo < cColumns) {
      s_dwColumn = adwColumns[iTo];
      Tell(TELL_CELL);
      return;
   }

   /* Said each time the key is pressed: a screen reader leaves out what has not changed. */
   Tell(s_iTold >= 0 && s_tell == TELL_EDGE ? TELL_CELL : TELL_EDGE);
}

BOOL
ColumnsKey(HWND hwndLB, UINT vkKey)
{
   INT iStep = vkKey == VK_LEFT ? -1 : 1;
   BOOL bShift = GetKeyState(VK_SHIFT) < 0;

   if (vkKey != VK_LEFT && vkKey != VK_RIGHT) {
      if (vkKey != VK_SHIFT)
         ColumnsNewLine();
      return FALSE;
   }

   if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 || (bShift && !s_bArranging) ||
      !(ViewOf(GetParent(hwndLB)) & VIEW_EVERYTHING) || !HasLine(hwndLB))
      return FALSE;

   if (hwndLB != s_hwndLB) {
      s_hwndLB = hwndLB;
      s_dwColumn = COLUMN_NAME;
      s_iTold = -1;
   }

   if (bShift) {
      DWORD adwColumns[COLUMNS_MAX];
      DWORD dwView = ViewOf(GetParent(hwndLB));
      INT cColumns = ColumnsShown(dwView, adwColumns);

      ColumnsMove(dwView, s_dwColumn, PlaceOf(s_dwColumn, adwColumns, cColumns) + iStep);
   } else {
      Walk(iStep);
   }
   return TRUE;
}

VOID
ColumnsNewLine(VOID)
{
   s_iTold = -1;
}

VOID
ColumnsForget(HWND hwndLB)
{
   if (hwndLB != s_hwndLB)
      return;

   if (s_bArranging)
      SendMessage(hwndStatus, SB_SIMPLE, 0, 0L);
   s_bArranging = FALSE;
   s_iTold = -1;
   if (s_dwColumn != COLUMN_NAME) {
      s_dwColumn = COLUMN_NAME;
      PaintLine(hwndLB);
   }
   s_hwndLB = NULL;
}

BOOL
ColumnsHasFrame(HWND hwndLB)
{
   return hwndLB == s_hwndLB && s_dwColumn != COLUMN_NAME;
}

VOID
ColumnsDrawFrame(HWND hwndList, LPDRAWITEMSTRUCT lpdis)
{
   HBRUSH hbr;
   RECT rc;

   if (!ColumnsHasFrame(lpdis->hwndItem) || !RectOf(hwndList, s_dwColumn, &lpdis->rcItem, &rc))
      return;

   hbr = CreateSolidBrush(GetTextColor(lpdis->hDC));
   if (hbr) {
      FrameRect(lpdis->hDC, &rc, hbr);
      DeleteObject(hbr);
   }
}

COLUMNTELL
ColumnsTell(HWND hwndLB, INT iItem, DWORD *pdwColumn)
{
   if (hwndLB != s_hwndLB)
      return TELL_LINE;

   *pdwColumn = s_dwColumn;
   if (iItem == s_iTold)
      return s_tell;
   return s_dwColumn == COLUMN_NAME ? TELL_LINE : TELL_DOWN;
}

/* ---- Arranging ---- */

/* Every window shows the new order. */
static VOID
ShowOrder(VOID)
{
   DWORD dwViewBefore = dwNewView;
   HWND hwnd, hwndDir;

   for (hwnd = GetWindow(hwndMDIClient, GW_CHILD); hwnd; hwnd = GetWindow(hwnd, GW_HWNDNEXT)) {
      if (GetWindow(hwnd, GW_OWNER))
         continue;

      if (hwnd == hwndSearch)
         SendMessage(hwnd, FS_CHANGEDISPLAY, CD_VIEW, 0L);
      else if ((hwndDir = HasDirWindow(hwnd)) != NULL && (GetWindowLongPtr(hwnd, GWL_VIEW) & VIEW_EVERYTHING))
         SendMessage(hwndDir, FS_CHANGEDISPLAY, CD_VIEW, MAKELPARAM(GetWindowLongPtr(hwnd, GWL_VIEW), TRUE));
   }
   dwNewView = dwViewBefore;
}

VOID
ColumnsMove(DWORD dwView, DWORD dwColumn, INT iTo)
{
   DWORD adwColumns[COLUMNS_MAX];
   INT cColumns = ColumnsShown(dwView, adwColumns);
   INT iFrom = PlaceOf(dwColumn, adwColumns, cColumns);
   INT iFirst, iStep, iColumn, i;

   for (iFirst = 0; iFirst < cColumns && !(adwColumns[iFirst] & VIEW_EVERYTHING); iFirst++)
      ;
   if (iFrom < iFirst) {
      if (s_hwndLB)
         Tell(TELL_NAMEFIRST);
      return;
   }

   iTo = min(max(iTo, iFirst), cColumns - 1);
   if (iTo != iFrom) {
      INT iPlace = 0, iPlaceTo = 0;

      /* Those that this view leaves out keep their places among the others. */
      for (i = 0; i < COLUMNS_MOVABLE; i++) {
         if (ColumnsAt(i) == dwColumn)
            iPlace = i;
         if (ColumnsAt(i) == adwColumns[iTo])
            iPlaceTo = i;
      }
      iStep = iPlaceTo > iPlace ? 1 : -1;
      iColumn = s_aiOrder[iPlace];
      for (i = iPlace; i != iPlaceTo; i += iStep)
         s_aiOrder[i] = s_aiOrder[i + iStep];
      s_aiOrder[iPlaceTo] = iColumn;

      WriteOrder();
      ShowOrder();
   }

   if (s_hwndLB) {
      s_dwColumn = dwColumn;
      Tell(TELL_PLACE);
   }
}

VOID
ColumnsUsual(VOID)
{
   HWND hwndLB;
   INT i;

   if (!s_bRead)
      ReadOrder();
   if (IsUsual())
      return;

   for (i = 0; i < COLUMNS_MOVABLE; i++)
      s_aiOrder[i] = i;
   WriteOrder();
   ShowOrder();

   /* The line is read again, in the new order. */
   hwndLB = GetFocus();
   if (hwndLB && GetDlgCtrlID(hwndLB) == IDCW_LISTBOX) {
      s_dwColumn = COLUMN_NAME;
      ColumnsNewLine();
      A11yLineChanged(hwndLB, (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L));
   }
}

BOOL
ColumnsAreArranged(VOID)
{
   return s_bArranging;
}

BOOL
ColumnsEnd(VOID)
{
   if (!s_bArranging)
      return FALSE;

   s_bArranging = FALSE;
   SendMessage(hwndStatus, SB_SIMPLE, 0, 0L);
   Tell(TELL_DONE);
   return TRUE;
}

/* The list box of the active window, if it shows details. */
static HWND
ListWithColumns(HWND hwndActive)
{
   HWND hwndList = hwndActive == hwndSearch ? hwndSearch : HasDirWindow(hwndActive);

   if (!hwndList || IsIconic(hwndActive) || !(ViewOf(hwndList) & VIEW_EVERYTHING))
      return NULL;
   return GetDlgItem(hwndList, IDCW_LISTBOX);
}

VOID
ColumnsArrange(HWND hwndActive)
{
   HWND hwndLB = ListWithColumns(hwndActive);
   WCHAR szText[TEXT_CCH];
   INT i;

   if (ColumnsEnd() || !hwndLB)
      return;

   /* Whoever leaves the list ends it, so that it is never left on by mistake. */
   SetFocus(hwndLB);
   if (GetFocus() != hwndLB || !HasLine(hwndLB))
      return;

   if (hwndLB != s_hwndLB)
      s_dwColumn = COLUMN_NAME;
   s_hwndLB = hwndLB;
   s_bArranging = TRUE;
   for (i = 0; i < COLUMNS_MOVABLE && !(s_dwColumn & VIEW_EVERYTHING); i++)
      s_dwColumn = ViewOf(GetParent(hwndLB)) & ColumnsAt(i);

   if (LoadString(hAppInstance, IDS_COLUMNS_HOW, szText, COUNTOF(szText))) {
      SendMessage(hwndStatus, SB_SETTEXT, SBT_NOBORDERS | 255, (LPARAM)szText);
      SendMessage(hwndStatus, SB_SIMPLE, 1, 0L);
   }
   Tell(TELL_BEGIN);
}

VOID
ColumnsMenu(HMENU hmenu, HWND hwndActive)
{
   if (!s_bRead)
      ReadOrder();
   CheckMenuItem(hmenu, IDM_COLUMNSARRANGE, MF_BYCOMMAND | (s_bArranging ? MF_CHECKED : MF_UNCHECKED));
   EnableMenuItem(hmenu, IDM_COLUMNSARRANGE, MF_BYCOMMAND | (ListWithColumns(hwndActive) ? MF_ENABLED : MF_GRAYED));
   EnableMenuItem(hmenu, IDM_COLUMNSUSUAL, MF_BYCOMMAND | (IsUsual() ? MF_GRAYED : MF_ENABLED));
}
