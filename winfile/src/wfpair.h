/********************************************************************

   wfpair.h

   Two folders side by side, to copy from one to the other.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* The command on the Window menu: puts this window and another one side by side, or lets them go again. */
VOID PairToggle(HWND hwndActive);

/* Ctrl+2: to the other one of the two. Without a pair it makes one. */
VOID PairGo(HWND hwndActive);

/* F6 and Shift+F6 go through the trees and the files of both. TRUE if the message was that, and has been dealt with. */
BOOL PairOnMessage(PMSG pMsg);

/* The main window has another size. */
VOID PairPlace(VOID);

/* The mark on the menu. */
VOID PairMenu(HMENU hmenu);

/* When files are copied or moved out of one of them, the field for where to has the other folder in it already. */
VOID PairFillTo(HWND hwndEdit, HWND hwndActive);
