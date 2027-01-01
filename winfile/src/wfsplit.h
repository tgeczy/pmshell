/********************************************************************

   wfsplit.h

   View, Split: how much of the window the tree of folders has.

   It was a line that followed the mouse, or the arrow keys two dots at
   a time, and never said where it was. Now it is a slider, and the window
   follows it. Dragging the line between the two with the mouse is as it
   was.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Asks how wide the tree is to be in this window. Cancel leaves it as it was. */
VOID SplitAsk(HWND hwndWindow);

/* Another place and size for a window, in which the tree and the files keep their shares. */
VOID SplitResize(HWND hwnd, INT x, INT y, INT cx, INT cy);
