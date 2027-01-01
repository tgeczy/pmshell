/*
 * EXITBUTTONS.H
 *   Exit Windows with a button for each choice, a picture on it and its
 *   word below, as people know it from Windows XP. One press and it is
 *   done: there is no OK.
 *
 *   The buttons are real ones with names and letters; only their looks are
 *   drawn here. Under high contrast the colours are those of Windows.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define EXITBUTTONS_MAX     8

/* Shows a button for each of these EXITWIN_*, and returns the one that was pressed, or EXITWIN_NOTHING. */
INT_PTR ExitButtons_Ask(HWND hwndOwner, const int *pnHow, UINT cHow);
