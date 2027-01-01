/********************************************************************

   wfnetmenu.h

   The menu for a line of the Network window: Shift+F10 and the right button.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Shows those commands of NETWORKMENU that are in puFits, at the line that is selected, or for the mouse where lPoint
   says; -1 is the keyboard. Returns the one that was chosen, or 0. */
UINT NetMenuAsk(HWND hwnd, HWND hwndList, LPARAM lPoint, const UINT *puFits, INT cFits);
