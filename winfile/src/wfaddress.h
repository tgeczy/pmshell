/********************************************************************

   wfaddress.h

   The address bar: the path of the folder, to be read, copied, or
   typed. Its list has the last ones that were typed, and the drives.

   It is hidden at first, and Address Bar on the View menu keeps it.
   Alt+D goes there in any case: hidden, it is there until the keyboard
   leaves it again.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Reads from winfile.ini whether it is to be there, and checks it in the menu. */
VOID AddressReadSetting(HMENU hBar);

/* Address Bar on the View menu: there, or not there. */
VOID AddressToggle(VOID);

/* Takes its place at the top of this part of the main window, and leaves the rest. */
VOID AddressPlace(LPRECT prc);

/* This window shows another folder now, or has become the active one. */
VOID AddressFollow(HWND hwndWindow);

/* TRUE if the message was a key for the address bar; it has been seen to then. */
BOOL AddressOnMessage(PMSG pMsg);

/* TRUE if the command was from the address bar. */
BOOL AddressOnCommand(WPARAM wParam, LPARAM lParam);

/* File Manager has the keyboard again: TRUE if it was in the address bar before, and is there now. */
BOOL AddressTakeFocus(VOID);
