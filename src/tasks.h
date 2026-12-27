/*
 * TASKS.H
 *   The windows a user would call open programs: the ones a list to
 *   switch between shows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Fills phwnd with the open windows, the one in front first and the
 * others in the order they were last used. Returns how many there are.
 */
UINT Tasks_List(HWND *phwnd, UINT cMax);

/* The window of such an app that is uppermost, or NULL if there is none on the screen. */
HWND Tasks_FindApp(void);

/* The same, but only the one of Settings. */
HWND Tasks_FindSettings(void);

/* TRUE if an app of the newer kind has a window, also a minimized one: Settings, or one from the Store. */
BOOL Tasks_HasApp(void);

/* What the list calls a window: its title, or without one the name of its program. */
void Tasks_GetName(HWND hwnd, WCHAR *pszOut, UINT cchOut);
