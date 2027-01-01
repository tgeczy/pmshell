/*
 * SEARCH.H
 *   The search box on the bar under the menu, and the window of its
 *   results. Enter in the box starts the best match. The
 *   results are a group window like any other, so every item command
 *   works on a result as it does on an item in its own group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Makes the search's controls as children of the frame, in the bar's font. */
BOOL Search_Create(HWND hwndFrame, HFONT hFont);

/* Lays the label, the box and the status line out in a row of the bar. */
void Search_Layout(int x, int y, int cx, int cy);

/* Puts the keyboard in the search box. */
void Search_Focus(void);

/* Shows something beside the Find box that is no match, and has a screen reader read it out. */
void Search_Tell(const WCHAR *pszText);

/* The same with a picture of a group beside it; it is read out only after so many milliseconds, if it still stands there. */
void Search_TellLater(const WCHAR *pszText, UINT msLater);

/* The same from any program: PMShell comes to the front. */
void Search_Show(void);

/* TRUE if the keyboard is in the search box. */
BOOL Search_HasFocus(void);

/* The window with the results is there. */
BOOL Search_HasResults(void);

/* Empties the box, removes the results, and goes back to the group before. */
void Search_Cancel(void);

/* Brings the results up to date, if they are shown. */
void Search_Update(void);

/* A notification from the search box; TRUE if it was one. */
BOOL Search_OnCommand(UINT id, UINT uCode);

/* The colours of the best match beside the box; NULL if the control is another one. */
HBRUSH Search_OnColor(HWND hwnd, HDC hdc);

/* A timer of the frame; TRUE if it was the search's. */
BOOL Search_OnTimer(UINT_PTR idTimer);

/* Looks at a message before the accelerators do; returns KEY_*. */
int  Search_PreTranslate(const MSG *pmsg);
