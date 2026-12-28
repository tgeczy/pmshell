/********************************************************************

   wfcolumns.h

   The columns of the file list: their order, and the one the keyboard
   is on.

   With details shown, Left and Right Arrow go through the size, the
   date and so on of a file, and Up and Down stay in that column. The
   name is always first. The others change places only while Arrange
   Columns on the View menu is on, never by a key pressed by accident.
   One order goes for all windows, and winfile.ini keeps it.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* The name, the short name, and the four that can change places. */
#define COLUMNS_MOVABLE    4
#define COLUMNS_MAX        (COLUMNS_MOVABLE + 2)
#define COLUMN_NAME        0

/* Where FixTabsAndThings leaves the width of the names, which has no tab stop. */
#define TAB_NAMEWIDTH      (MAX_TAB_COLUMNS - 1)

/* VIEW_SIZE, VIEW_DATE, VIEW_TIME or VIEW_FLAGS: the one at this place among the four. */
DWORD ColumnsAt(INT iPlace);

/* The columns that this view shows, from the left. Returns how many; none if there are only names. */
INT ColumnsShown(DWORD dwView, DWORD adwColumns[COLUMNS_MAX]);

/* The word above a column. */
VOID ColumnsWord(DWORD dwColumn, LPWSTR pszWord, INT cchWord);

/*
 * Where the columns of a file list end, from the left side of a line.
 * hwndList is the window around the list box.
 */
INT ColumnsEdges(HWND hwndList, DWORD dwView, INT axRight[COLUMNS_MAX]);

/* A key in the list box: TRUE if it was one of the columns' and the list box is to leave it alone. */
BOOL ColumnsKey(HWND hwndLB, UINT vkKey);

/* The keyboard goes elsewhere, or other files come: back to whole lines, and no more arranging. */
VOID ColumnsForget(HWND hwndLB);

/* The line was chosen in another way than with Left and Right. */
VOID ColumnsNewLine(VOID);

/* TRUE if a column has a frame around it, so that a line cannot be painted by turning its focus over. */
BOOL ColumnsHasFrame(HWND hwndLB);

/* The thin frame around the column the keyboard is on. */
VOID ColumnsDrawFrame(HWND hwndList, LPDRAWITEMSTRUCT lpdis);

/* What a screen reader is to be told of a line. */
typedef enum {
   TELL_LINE,        /* all of it */
   TELL_DOWN,        /* came to it along a column: what is in the column, then the name */
   TELL_CELL,        /* came to the column: its word and what is in it */
   TELL_EDGE,        /* the same, and there are no more columns on this side */
   TELL_PLACE,       /* which place the column has now */
   TELL_BEGIN,       /* the same, as the arranging begins */
   TELL_NAMEFIRST,   /* the name does not move */
   TELL_DONE         /* the arranging has ended */
} COLUMNTELL;

COLUMNTELL ColumnsTell(HWND hwndLB, INT iItem, DWORD *pdwColumn);

/* ---- Arranging ---- */

/* The commands on the View menu, for the active window; and the state they have in it. */
VOID ColumnsArrange(HWND hwndActive);
VOID ColumnsUsual(VOID);
VOID ColumnsMenu(HMENU hmenu, HWND hwndActive);

BOOL ColumnsAreArranged(VOID);

/* Escape and Enter. TRUE if there was something to end. */
BOOL ColumnsEnd(VOID);

/* The column goes to this place, counted among those shown. */
VOID ColumnsMove(DWORD dwView, DWORD dwColumn, INT iTo);
