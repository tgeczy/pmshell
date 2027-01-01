/********************************************************************

   wfnetmenu.c

   The menu for a line of the Network window: see wfnetmenu.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetmenu.h"

#include <commctrl.h>

static BOOL
Fits(UINT uId, const UINT *puFits, INT cFits)
{
   while (cFits-- > 0)
      if (puFits[cFits] == uId)
         return TRUE;
   return FALSE;
}

/* No line between the commands comes first, last, or twice. */
static VOID
TakeOut(HMENU hmenu, const UINT *puFits, INT cFits)
{
   BOOL bLine = TRUE;
   INT i;

   for (i = 0; i < GetMenuItemCount(hmenu);) {
      UINT uId = GetMenuItemID(hmenu, i);

      if (uId ? !Fits(uId, puFits, cFits) : bLine)
         DeleteMenu(hmenu, i, MF_BYPOSITION);
      else {
         bLine = !uId;
         i++;
      }
   }
   if (bLine && i > 0)
      DeleteMenu(hmenu, i - 1, MF_BYPOSITION);
}

static POINT
PlaceOf(HWND hwndList, LPARAM lPoint)
{
   POINT pt;
   RECT rc;
   INT i = ListView_GetNextItem(hwndList, -1, LVNI_SELECTED);

   pt.x = (SHORT)LOWORD(lPoint);
   pt.y = (SHORT)HIWORD(lPoint);
   if (lPoint != -1)
      return pt;
   ListView_EnsureVisible(hwndList, max(i, 0), FALSE);
   SetRectEmpty(&rc);
   ListView_GetItemRect(hwndList, max(i, 0), &rc, LVIR_LABEL);
   pt.x = rc.left + (rc.bottom - rc.top);
   pt.y = rc.bottom;
   ClientToScreen(hwndList, &pt);
   return pt;
}

UINT
NetMenuAsk(HWND hwnd, HWND hwndList, LPARAM lPoint, const UINT *puFits, INT cFits)
{
   HMENU hmenu = LoadMenu(hAppInstance, L"NETWORKMENU");
   POINT pt = PlaceOf(hwndList, lPoint);
   UINT uId = 0;

   if (hmenu) {
      TakeOut(GetSubMenu(hmenu, 0), puFits, cFits);
      uId = (UINT)TrackPopupMenu(GetSubMenu(hmenu, 0), TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0,
         hwnd, NULL);
      DestroyMenu(hmenu);
   }
   return uId;
}
