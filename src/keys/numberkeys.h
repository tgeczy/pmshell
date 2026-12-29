/*
 * NUMBERKEYS.H
 *   Windows+1 to Windows+9 and Windows+0: each can have a program of the
 *   user's choice. It is started, or if it is open, gone to; once more
 *   goes to its next window. With Shift it is started again.
 *
 *   They are there when PMShell is the shell. Beside Explorer they belong
 *   to the taskbar.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define NUMBERKEYS          10          /* 1 to 10; the last one is on the key 0 */

/* What WM_HOTKEY says for them: from here on those without Shift, and then those with it. Below HOTKEY_SHORTCUTS. */
#define HOTKEY_NUMBERS      0x80

void NumberKeys_Take(BOOL fTake);

/* What runs apps is gone: those that it had are asked for again. */
void NumberKeys_Retry(void);

/* FALSE if the key is not one of these. */
BOOL NumberKeys_On(int idHotKey);

/* "Windows+3" */
void NumberKeys_GetKeyName(UINT nKey, WCHAR *pszOut, UINT cchOut);

/* The program a number has: the path of its item. FALSE if it is free, or its program gone. */
BOOL NumberKeys_Get(UINT nKey, WCHAR *pszPath, UINT cchPath);

/* Gives the number to a program, or with NULL to none. A program has one number: another one it had is free then. */
void NumberKeys_Set(UINT nKey, const WCHAR *pszPath);

/* The number of a program, or 0. */
UINT NumberKeys_Find(const WCHAR *pszPath);

/* PMShell has moved an item, or given it another name. */
void NumberKeys_OnMoved(const WCHAR *pszPath, const WCHAR *pszNewPath);

/* The name the user knows an item by. */
void NumberKeys_GetProgramName(const WCHAR *pszPath, WCHAR *pszOut, UINT cchOut);
