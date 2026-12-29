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

/* Reads from winfile.ini whether Enter opens all, or only the first. */
VOID MarkReadSettings(VOID);
BOOL MarkOpensAll(VOID);
VOID MarkSetOpensAll(BOOL bAll);

/* A key in a list of files. TRUE if it was one of these, and has done its work. */
BOOL MarkKey(HWND hwndLB, UINT vkKey);

/*
 * Enter with the keyboard in a list of files: opens all that is selected.
 * FALSE if that is not more than one; it is opened as always then.
 */
BOOL MarkOpen(HWND hwndActive);
