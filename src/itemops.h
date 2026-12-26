/*
 * ITEMOPS.H
 *   The commands of the File menu that act on the selected item or on
 *   the current group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Starts the selected item; on a minimized group, opens the group. */
void Items_Open(HWND hwndOwner, BOOL fAsAdministrator);

/* Opens File Manager, the program file that lies beside PMShell's own. */
void Items_OpenFileManager(HWND hwndOwner);

/* Where that is. */
BOOL Items_GetFileManager(WCHAR *pszOut, UINT cchOut);

/* Moves or copies the selected item to a group the user picks. */
void Items_MoveOrCopy(HWND hwndOwner, BOOL fMove);

/* Deletes the selected item, to the Recycle Bin, after asking. */
void Items_Delete(HWND hwndOwner);

/* Shows the shell's property sheet of the selected item. */
void Items_Properties(HWND hwndOwner);

/* Makes a new item in the current group. */
void Items_New(HWND hwndOwner);

/* Makes a new, empty group. */
void Groups_New(HWND hwndOwner);
