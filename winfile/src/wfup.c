/********************************************************************

   wfup.c

   Alt+Up Arrow and Backspace: see wfup.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfup.h"

/* The list whose own Backspace goes up, as it did before Windows Vista: the one with the keyboard, or the files when it is on the drives. */
static HWND
FindList(HWND hwndFocus)
{
   WCHAR szClass[32] = L"";
   HWND hwndActive = (HWND)SendMessage(hwndMDIClient, WM_MDIGETACTIVE, 0, 0L);
   HWND hwndTree, hwndDir;

   GetClassName(hwndFocus, szClass, COUNTOF(szClass));

   /* The Network window. */
   if (GetAncestor(hwndFocus, GA_ROOT) != hwndFrame)
      return lstrcmpi(szClass, WC_LISTVIEW) == 0 ? hwndFocus : NULL;

   /* A box that opens takes the key itself, to close. */
   if (!hwndActive || lstrcmpi(szClass, WC_EDIT) == 0 || lstrcmpi(szClass, WC_COMBOBOX) == 0)
      return NULL;

   hwndTree = HasTreeWindow(hwndActive);
   hwndDir = HasDirWindow(hwndActive);
   if (hwndTree && (!hwndDir || IsChild(hwndTree, hwndFocus)))
      return GetDlgItem(hwndTree, IDCW_TREELISTBOX);
   return hwndDir ? GetDlgItem(hwndDir, IDCW_LISTBOX) : NULL;
}

BOOL
UpOnMessage(PMSG pMsg)
{
   HWND hwndList;
   BOOL bUp = pMsg->message == WM_SYSKEYDOWN && pMsg->wParam == VK_UP;
   BOOL bBack = pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_BACK;

   if ((!bUp && !bBack) || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0 ||
      !IsWindowEnabled(GetAncestor(pMsg->hwnd, GA_ROOT)))
      return FALSE;

   hwndList = FindList(pMsg->hwnd);
   if (!hwndList)
      return FALSE;

   /* The Network window has no history; there both keys go up. */
   if (bBack) {
      if (GetAncestor(hwndList, GA_ROOT) != hwndFrame)
         return FALSE;
      TypeAheadString(CHAR_NULL, NULL);
      SendMessage(hwndFrame, WM_COMMAND, IDM_HISTORYBACK, 0L);
      return TRUE;
   }

   /* Windows has to know of the key, or Alt let go counts as Alt alone, and the menu bar takes the next letter. */
   DispatchMessage(pMsg);
   SendMessage(hwndList, WM_KEYDOWN, VK_BACK, 1L);
   return TRUE;
}
