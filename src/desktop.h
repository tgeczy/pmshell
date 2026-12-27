/*
 * DESKTOP.H
 *   The Desktop as a group: the user's own and the one shared by all
 *   users, read as one. It is a window beside those of the groups, with
 *   everything on it that Explorer would show there, so not only shortcuts
 *   but documents, programs and folders as well, and the Recycle Bin and
 *   the user's own folder, see places.h. It has a button of its
 *   own on the toolbar and is on Windows+D.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* The two folders, in place of the real ones; for the tests. A folder that is not there is left out. */
void Desktop_SetFolders(const WCHAR *pszUser, const WCHAR *pszCommon);

/* TRUE if there is a Desktop at all. */
BOOL Desktop_IsThere(void);

/* Adds the group to those of the Start Menu. */
void Desktop_AddGroup(PMMODEL *pm);

/* Reads what is in the group again. */
void Desktop_Rescan(PMGROUP *pg);

/* TRUE if something has come, gone or changed its name since it was read. */
BOOL Desktop_HasChanged(void);

/* The folder where something new is put. */
BOOL Desktop_GetUserFolder(WCHAR *pszOut, UINT cchOut);

/* The group in g_model, or NULL. */
PMGROUP *Desktop_GetGroup(void);

/*
 * From any program to the Desktop. There already, back to the program
 * the user came from. FALSE if there is no Desktop.
 */
BOOL Desktop_Show(void);

/* One of the two folders it shows; "" if there is none. */
void Desktop_GetFolder(BOOL fCommon, WCHAR *pszOut, UINT cchOut);
