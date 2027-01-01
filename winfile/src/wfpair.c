/********************************************************************

   wfpair.c

   Two folders side by side: see wfpair.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfa11y.h"
#include "wfpair.h"
#include "wfsplit.h"

#define CLOSE_MS        100
#define CLOSE_TRIES     600

static HWND s_ahwnd[2];       /* the one on the left, the one on the right */
static RECT s_arc[2];         /* where each was before */
static BOOL s_bWasZoomed;     /* the first one filled the whole window */
static BOOL s_bOpened;        /* the second one was opened for this */

static BOOL s_bMaking;        /* while the second one reads its folder, the user can go on pressing keys */
static BOOL s_bEndWhenMade;

static HWND s_hwndClosing;    /* that one, when it is to go */
static HWND s_hwndStays;
static UINT_PTR s_idClosing;
static INT s_cTries;

static BOOL
IsFolderWindow(HWND hwnd)
{
   return hwnd && hwnd != hwndSearch && IsWindow(hwnd) && GetParent(hwnd) == hwndMDIClient && !GetWindow(hwnd, GW_OWNER);
}

/* A pair ends when one of the two is closed. */
static BOOL
IsOn(VOID)
{
   return IsFolderWindow(s_ahwnd[0]) && IsFolderWindow(s_ahwnd[1]);
}

static HWND
OtherOf(HWND hwndActive)
{
   if (!IsOn() || (hwndActive != s_ahwnd[0] && hwndActive != s_ahwnd[1]))
      return NULL;
   return s_ahwnd[hwndActive == s_ahwnd[0]];
}

/* The first folder window from this one on. The order is that of their use. */
static HWND
NextFolderWindow(HWND hwnd)
{
   while (hwnd && (!IsFolderWindow(hwnd) || IsIconic(hwnd)))
      hwnd = GetWindow(hwnd, GW_HWNDNEXT);
   return hwnd;
}

static VOID
GoTo(HWND hwnd)
{
   if (IsIconic(hwnd))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwnd, 0L);
   SendMessage(hwndMDIClient, WM_MDIACTIVATE, (WPARAM)hwnd, 0L);
}

VOID
PairPlace(VOID)
{
   RECT rc;
   INT cx, i;

   /* One that fills the whole window or is an icon was made so by the user. */
   if (!IsOn() || IsZoomed(s_ahwnd[0]) || IsZoomed(s_ahwnd[1]) || IsIconic(s_ahwnd[0]) || IsIconic(s_ahwnd[1]))
      return;

   GetClientRect(hwndMDIClient, &rc);
   cx = rc.right / 2;
   for (i = 0; i < 2; i++)
      SplitResize(s_ahwnd[i], i * cx, 0, cx, rc.bottom);
}

/* Two windows with the same folder have a number in the title. The one that stays does not need it. */
static VOID
TakeNumberAway(HWND hwnd)
{
   WCHAR szText[2 * MAXPATHLEN + 10];

   if (!IsFolderWindow(hwnd))
      return;
   GetMDIWindowText(hwnd, szText, COUNTOF(szText));
   SetMDIWindowText(hwnd, szText);
}

/* A title and a file are read, but that there are two now, or one, would be told by nothing else. */
static VOID
Tell(UINT ids)
{
   static HWND s_hwndWords;
   WCHAR szWords[64];

   if (!s_hwndWords)
      s_hwndWords = CreateWindowEx(0, WC_STATIC, NULL, WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwndFrame, NULL, hAppInstance, NULL);
   if (!s_hwndWords || !LoadString(hAppInstance, ids, szWords, COUNTOF(szWords)))
      return;
   SetWindowText(s_hwndWords, szWords);
   A11yTell(s_hwndWords);
}

static VOID
StopClosing(VOID)
{
   if (s_idClosing)
      KillTimer(NULL, s_idClosing);
   s_idClosing = 0;
   s_hwndClosing = NULL;
}

/* A window that still reads its folders does not close, so it is asked until it does. */
static VOID CALLBACK
OnClosing(HWND hwnd, UINT uMsg, UINT_PTR id, DWORD dwTime)
{
   UNREFERENCED_PARAMETER(hwnd);
   UNREFERENCED_PARAMETER(uMsg);
   UNREFERENCED_PARAMETER(id);
   UNREFERENCED_PARAMETER(dwTime);

   if (IsFolderWindow(s_hwndClosing))
      SendMessage(s_hwndClosing, WM_CLOSE, 0, 0L);
   if (!IsFolderWindow(s_hwndClosing) || --s_cTries <= 0) {
      StopClosing();
      TakeNumberAway(s_hwndStays);
   }
}

static VOID
CloseSecond(HWND hwnd, HWND hwndStays)
{
   SendMessage(hwnd, WM_CLOSE, 0, 0L);
   if (!IsFolderWindow(hwnd)) {
      TakeNumberAway(hwndStays);
      return;
   }

   StopClosing();
   s_hwndClosing = hwnd;
   s_hwndStays = hwndStays;
   s_cTries = CLOSE_TRIES;
   s_idClosing = SetTimer(NULL, 0, CLOSE_MS, OnClosing);
}

/* Where a window is when it neither fills the main one nor is an icon. */
static VOID
GetPlace(HWND hwnd, RECT *prc)
{
   WINDOWPLACEMENT wp;

   wp.length = sizeof(wp);
   GetWindowPlacement(hwnd, &wp);
   *prc = wp.rcNormalPosition;
}

static VOID
PutBack(INT i)
{
   if (IsZoomed(s_ahwnd[i]) || IsIconic(s_ahwnd[i]))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)s_ahwnd[i], 0L);
   SplitResize(s_ahwnd[i], s_arc[i].left, s_arc[i].top, s_arc[i].right - s_arc[i].left, s_arc[i].bottom - s_arc[i].top);
}

static BOOL
IsSameChosen(VOID)
{
   return GetPrivateProfileInt(szSettings, szPairSame, FALSE, szTheINIFile) != 0;
}

/* Another window with the folder of this one, that looks the same. */
static HWND
OpenSame(HWND hwndFirst)
{
   WCHAR szFolder[2 * MAXPATHLEN];
   HWND hwndTree = HasTreeWindow(hwndFirst);
   HWND hwndNew;
   INT dxSplit = !HasDirWindow(hwndFirst) ? 10000 : !hwndTree ? 0 : GetSplit(hwndFirst);

   SendMessage(hwndFirst, FS_GETDIRECTORY, MAXPATHLEN, (LPARAM)szFolder);
   AddBackslash(szFolder);
   SendMessage(hwndFirst, FS_GETFILESPEC, MAXPATHLEN, (LPARAM)(szFolder + lstrlen(szFolder)));

   dwNewSort = (DWORD)GetWindowLongPtr(hwndFirst, GWL_SORT);
   dwNewView = (DWORD)GetWindowLongPtr(hwndFirst, GWL_VIEW);
   dwNewAttribs = (DWORD)GetWindowLongPtr(hwndFirst, GWL_ATTRIBS);

   hwndNew = CreateTreeWindow(szFolder, CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, dxSplit);
   hwndTree = hwndNew ? HasTreeWindow(hwndNew) : NULL;
   if (hwndTree)
      SendMessage(hwndTree, TC_SETDRIVE, MAKELONG(MAKEWORD(FALSE, 0), TRUE), 0L);
   return hwndNew;
}

static VOID
Make(HWND hwndActive)
{
   HWND hwndFirst = NextFolderWindow(hwndActive);
   HWND hwndSecond;

   if (!hwndFirst)
      hwndFirst = NextFolderWindow(GetWindow(hwndMDIClient, GW_CHILD));
   if (!hwndFirst)
      return;

   s_bWasZoomed = IsZoomed(hwndFirst);
   hwndSecond = NextFolderWindow(GetWindow(hwndFirst, GW_HWNDNEXT));
   if (hwndSecond != s_hwndClosing && IsSameChosen())
      hwndSecond = NULL;
   s_bOpened = !hwndSecond || hwndSecond == s_hwndClosing;
   StopClosing();
   if (!hwndSecond)
      hwndSecond = OpenSame(hwndFirst);
   if (hwndSecond == hwndFirst || !IsFolderWindow(hwndSecond) || !IsFolderWindow(hwndFirst))
      return;

   s_ahwnd[0] = hwndFirst;
   s_ahwnd[1] = hwndSecond;
   GetPlace(hwndFirst, &s_arc[0]);
   GetPlace(hwndSecond, &s_arc[1]);
   if (IsZoomed(hwndFirst))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwndFirst, 0L);
   if (IsZoomed(hwndSecond))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwndSecond, 0L);
   PairPlace();
   GoTo(hwndSecond);
   Tell(IDS_PAIR_TWO);
}

static VOID
Begin(HWND hwndActive)
{
   s_bEndWhenMade = FALSE;
   s_bMaking = TRUE;
   Make(hwndActive);
   s_bMaking = FALSE;
   if (s_bEndWhenMade)
      PairEnd();
}

VOID
PairEnd(VOID)
{
   HWND hwndFirst = s_ahwnd[0];
   HWND hwndSecond = s_ahwnd[1];

   if (s_bMaking) {
      s_bEndWhenMade = TRUE;
      return;
   }

   /* There is one already. */
   if (!IsOn()) {
      MessageBeep(0);
      return;
   }

   if (!s_bOpened)
      PutBack(1);
   PutBack(0);
   s_ahwnd[0] = s_ahwnd[1] = NULL;

   GoTo(hwndFirst);
   if (s_bWasZoomed)
      SendMessage(hwndMDIClient, WM_MDIMAXIMIZE, (WPARAM)hwndFirst, 0L);
   if (s_bOpened)
      CloseSecond(hwndSecond, hwndFirst);
   Tell(IDS_PAIR_ONE);
}

VOID
PairToggle(HWND hwndActive)
{
   if (s_bMaking)
      s_bEndWhenMade = !s_bEndWhenMade;
   else if (IsOn())
      PairEnd();
   else
      Begin(hwndActive);
}

VOID
PairFillChoice(HWND hwndCombo)
{
   WCHAR szChoice[128];
   INT i;

   for (i = 0; i < 2; i++) {
      LoadString(hAppInstance, IDS_PAIR_LAST + i, szChoice, COUNTOF(szChoice));
      SendMessage(hwndCombo, CB_ADDSTRING, 0, (LPARAM)szChoice);
   }
   SendMessage(hwndCombo, CB_SETCURSEL, IsSameChosen(), 0L);
}

VOID
PairSaveChoice(HWND hwndCombo)
{
   WritePrivateProfileBool(szPairSame, SendMessage(hwndCombo, CB_GETCURSEL, 0, 0L) == 1);
}

/* The tree and the files of a window, as far as the keyboard can be on them. Returns how many it has written. */
static INT
AddPanes(HWND hwnd, HWND *phwndPanes)
{
   HWND hwndTree = HasTreeWindow(hwnd);
   HWND hwndDir = HasDirWindow(hwnd);
   HWND hwndFiles = hwndDir ? GetDlgItem(hwndDir, IDCW_LISTBOX) : NULL;
   PVOID pv = NULL;
   INT c = 0;

   if (hwndTree)
      phwndPanes[c++] = hwndTree;

   /* As with Tab, a folder without files is passed over. */
   if (hwndFiles && SendMessage(hwndFiles, LB_GETTEXT, 0, (LPARAM)&pv) != LB_ERR && pv)
      phwndPanes[c++] = hwndFiles;
   return c;
}

BOOL
PairOnMessage(PMSG pMsg)
{
   HWND ahwndPanes[4];
   HWND hwndActive, hwndOther;
   INT cOwn, cAll, iPane;

   if (pMsg->message != WM_KEYDOWN || pMsg->wParam != VK_F6 || GetKeyState(VK_CONTROL) < 0)
      return FALSE;

   hwndActive = (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
   hwndOther = OtherOf(hwndActive);
   if (!hwndOther)
      return FALSE;

   cOwn = AddPanes(hwndActive, ahwndPanes);
   cAll = cOwn + AddPanes(hwndOther, ahwndPanes + cOwn);
   for (iPane = 0; iPane < cOwn && pMsg->hwnd != ahwndPanes[iPane] && !IsChild(ahwndPanes[iPane], pMsg->hwnd); iPane++)
      ;
   /* On the drives, or beside them: from there the key goes on as it always did. */
   if (iPane == cOwn || cAll < 2)
      return FALSE;

   iPane = (iPane + (GetKeyState(VK_SHIFT) < 0 ? cAll - 1 : 1)) % cAll;
   if (iPane >= cOwn)
      GoTo(hwndOther);
   SetFocus(ahwndPanes[iPane]);
   return TRUE;
}

VOID
PairMenu(HMENU hmenu)
{
   CheckMenuItem(hmenu, IDM_PAIR, MF_BYCOMMAND | (IsOn() ? MF_CHECKED : MF_UNCHECKED));
}

VOID
PairFillTo(HWND hwndEdit, HWND hwndActive)
{
   HWND hwndOther = OtherOf(hwndActive);
   WCHAR szFolder[2 * MAXPATHLEN];

   if (!hwndOther)
      return;

   SendMessage(hwndOther, FS_GETDIRECTORY, MAXPATHLEN, (LPARAM)szFolder);
   CheckEsc(szFolder);
   SetWindowText(hwndEdit, szFolder);
}
