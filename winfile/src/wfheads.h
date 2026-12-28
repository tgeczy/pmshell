/********************************************************************

   wfheads.h

   The headings above the file list, when it shows details.

   They are for the eye and the mouse: a click sorts, and while Arrange
   Columns is on they can be dragged into another order. The keyboard
   never stops on them; it has the columns themselves, see wfcolumns.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/*
 * Puts the list box, and the headings above it if there are any, into the
 * window around them, which is this large. A list box that is drawn without
 * its border goes cxOut beyond the sides.
 */
VOID HeadsPlace(HWND hwndList, INT cx, INT cy, INT cxOut);

/* What the word above a column needs, for one that is wider than what is below it. */
INT HeadsWidth(HDC hdc, DWORD dwColumn);

/* Words, widths and the mark of the order. Any thread may ask for it. */
VOID HeadsFill(HWND hwndLB);

/* The list has been scrolled sideways: lines begin at xLine now. */
VOID HeadsFollow(HWND hwndList, INT xLine);

/* WM_NOTIFY of the window around the list. */
LRESULT HeadsNotify(HWND hwndList, LPARAM lParam);
