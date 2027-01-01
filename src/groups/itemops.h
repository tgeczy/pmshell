/*
 * ITEMOPS.H
 *   The commands of the File menu that act on the selected item or on
 *   the current group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Starts the selected item, fHow being LAUNCH_* of sysint.h; on a minimized group, opens the group. */
void Items_Open(HWND hwndOwner, UINT fHow);

/* Starts a shortcut, whichever group it is in; one of an app opens the app. */
BOOL Items_Start(HWND hwndOwner, const WCHAR *pszPath, UINT fHow);

/* The same, and PMShell is minimized after it, if the user has chosen that. */
void Items_Launch(HWND hwndOwner, const WCHAR *pszPath, UINT fHow);

/* The items of the current group in another order, ITEMS_*; and the selected one a place up or down. */
void Items_SortBy(HWND hwndOwner, int nOrder);
void Items_MoveInGroup(HWND hwndOwner, BOOL fUp);

/* Programs have been started: the groups that go by that are put in order, while nobody is in them. */
void Items_SortOpened(void);

/* The group has changed on the disk: it is read and shown again. The user stays on their item. */
void Items_GroupChanged(PMGROUP *pg);

/* Where something new in the group is put. */
BOOL Items_GetFolderFor(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut);

/* Opens File Manager, the program file that lies beside PMShell's own. */
void Items_OpenFileManager(HWND hwndOwner);

/* Windows+E: File Manager, or Explorer where the user wants it to start, if it opens the folders. */
void Items_OpenFolders(HWND hwndOwner);

/* TRUE if folders are to open in File Manager, and it is there; pszOut gets the path of its program, or is NULL. */
BOOL Items_IsFileManagerChosen(WCHAR *pszOut, UINT cchOut);

/* Another program wants this file shown in its folder: it opens where folders open, with the file selected. */
BOOL Items_ShowInFolder(const WCHAR *pszPath);

/* Where that is. */
BOOL Items_GetFileManager(WCHAR *pszOut, UINT cchOut);

/* Moves or copies the selected item to a group the user picks. */
void Items_MoveOrCopy(HWND hwndOwner, BOOL fMove);

/* The same to this group, for a drag with the mouse. */
void Items_MoveOrCopyTo(HWND hwndOwner, PMGROUP *pgTarget, BOOL fMove);

/* Asks for another name for the selected item. */
void Items_Rename(HWND hwndOwner);

/* Deletes the selected item, after asking: to the Recycle Bin, or for good. */
void Items_Delete(HWND hwndOwner, BOOL fForever);

/* Asks which of Windows+1 to Windows+0 is to start the selected item. */
void Items_ChooseNumber(HWND hwndOwner);

/* Shows the shell's property sheet of the selected item. */
void Items_Properties(HWND hwndOwner);

/* Makes a new item in the current group. */
void Items_New(HWND hwndOwner);

/* The Desktop is read again if something on it has changed. The user stays where they are. */
void Items_UpdateDesktop(void);
