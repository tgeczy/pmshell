/********************************************************************

   wfmark.h

   Several files at once, as in Explorer: Ctrl with the arrow keys goes
   on without changing what is selected, Ctrl+Space selects a line or
   takes it out, and Enter opens all that is selected.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/*
 * Reads from winfile.ini whether this is wanted. If not, the keys do what
 * they do in every list, and Enter opens the first of the files.
 */
VOID MarkReadSettings(VOID);
BOOL MarkIsOn(VOID);
VOID MarkTurnOn(BOOL bOn);

/*
 * Shift+F8 in a list of files, and Shift+F8 or Escape again: the arrow keys
 * only go through the files, and Space chooses one or takes it out. While that
 * is on, a screen reader is told of each file first whether it is chosen.
 */
VOID MarkMode(HWND hwndActive);
VOID MarkEnd(HWND hwndActive);
VOID MarkMenu(HMENU hmenu, HWND hwndActive);

/* Typing a name goes to a file. TRUE if that is all, and the file is not to be chosen. */
BOOL MarkGoTo(HWND hwndLB, INT iItem);

/* What is told before the name of a line: up to two words, 0 for none. */
VOID MarkWords(HWND hwndLB, INT iItem, UINT aids[2]);

/* TRUE if that says already that the line is not chosen, and its state need not say it as well. */
BOOL MarkTellsState(HWND hwndLB, INT iItem);

/* A key in a list of files. TRUE if it was one of these, and has done its work. */
BOOL MarkKey(HWND hwndLB, UINT vkKey);

/*
 * Enter with the keyboard in a list of files: opens all that is selected.
 * FALSE if that is not more than one; it is opened as always then.
 */
BOOL MarkOpen(HWND hwndActive);
