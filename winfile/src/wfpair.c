/********************************************************************

   wfpair.c

   Two folders side by side: see wfpair.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfpair.h"
#include "wfsplit.h"

static HWND s_ahwnd[2];       /* the one on the left, the one on the right */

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

static VOID
Begin(HWND hwndActive)
{
   HWND hwndFirst = NextFolderWindow(hwndActive);
   HWND hwndSecond;

   if (!hwndFirst)
      hwndFirst = NextFolderWindow(GetWindow(hwndMDIClient, GW_CHILD));
   if (!hwndFirst)
      return;

   hwndSecond = NextFolderWindow(GetWindow(hwndFirst, GW_HWNDNEXT));
   if (!hwndSecond) {
      NewTree((INT)SendMessage(hwndFirst, FS_GETDRIVE, 0, 0L) - CHAR_A, hwndFirst);
      hwndSecond = (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
   }
   if (hwndSecond == hwndFirst || !IsFolderWindow(hwndSecond))
      return;

   s_ahwnd[0] = hwndFirst;
   s_ahwnd[1] = hwndSecond;
   if (IsZoomed(hwndFirst))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwndFirst, 0L);
   if (IsZoomed(hwndSecond))
      SendMessage(hwndMDIClient, WM_MDIRESTORE, (WPARAM)hwndSecond, 0L);
   PairPlace();
   GoTo(hwndSecond);
}

VOID
PairToggle(HWND hwndActive)
{
   if (IsOn())
      s_ahwnd[0] = s_ahwnd[1] = NULL;
   else
      Begin(hwndActive);
}

VOID
PairGo(HWND hwndActive)
{
   HWND hwndOther = OtherOf(hwndActive);

   /* The key opens the list of drives when the keyboard is there, as in every such list. */
   if (GetFocus() == hwndDriveList)
      SendMessage(hwndDriveList, CB_SHOWDROPDOWN, !SendMessage(hwndDriveList, CB_GETDROPPEDSTATE, 0, 0L), 0L);
   else if (hwndOther)
      GoTo(hwndOther);
   else if (IsOn())
      GoTo(s_ahwnd[0]);
   else
      Begin(hwndActive);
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
