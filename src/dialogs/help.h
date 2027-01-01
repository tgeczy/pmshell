/*
 * HELP.H
 *   The help file, pmshell.chm, which lies beside the program, and the
 *   list of keys.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Opens the help file in the help viewer of Windows, or brings it to the
 * front if it is open already. Shows the list of keys if that cannot be
 * done, so that F1 is never a dead key.
 */
void Help_ShowTopics(HWND hwndOwner);

/* F1 on a command of a menu: the page about it. */
void Help_ShowCommand(HWND hwndOwner, UINT idCommand);

/* The page about a command, or NULL if it has none of its own. */
const WCHAR *Help_GetPage(UINT idCommand);

/* The list of keys, in a message box. */
void Help_ShowKeys(HWND hwndOwner);

/* Uses a help file of the caller's choosing. The tests use this. */
void Help_SetFile(const WCHAR *pszFile);
