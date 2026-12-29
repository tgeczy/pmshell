/*
 * WINKEY.H
 *   The Windows key by itself, which goes to PMShell if the user has
 *   chosen that in the settings and PMShell is the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Sent to the frame when the Windows key was pressed and let go by itself. */
#define WM_WINKEY   (WM_APP + 2)

/*
 * Told of every key, in order; TRUE when a Windows key has been let go
 * and nothing else was pressed meanwhile. fHeld: for Windows the key was
 * down already. fModifiers: Ctrl, Alt or Shift is down.
 */
BOOL WinKey_IsTap(UINT vkKey, BOOL fDown, BOOL fHeld, BOOL fModifiers);

/* Brings PMShell to the front; there already, goes to the current group. */
void WinKey_On(void);

/* The Windows key was pressed by itself: does what was chosen on F3. */
void WinKey_OnTap(void);

/* These two are for the table in sysint.c. */

/* Starts or stops watching the keyboard for the Windows key. */
BOOL WinKey_Watch(BOOL fWatch);

/* TRUE if another program has the Windows key; its name, as far as it is known. */
BOOL WinKey_GetHolder(WCHAR *pszOut, UINT cchOut);
