/*
 * STARTMENU.H
 *   The Start Menu as the store of the groups: every folder below
 *   Programs is a group, every shortcut in it an item. The user's own
 *   Start Menu and the one shared by all users are read as one.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Finds the two Programs folders of Windows, unless StartMenu_SetRoots chose others. */
void StartMenu_Init(void);

/* One of the two folders; "" if there is none. */
void StartMenu_GetRoot(BOOL fCommon, WCHAR *pszOut, UINT cchOut);

/*
 * Reads the groups from two folders of the caller's choosing instead of
 * the two Programs folders of Windows; either may be NULL for none.
 * The tests use this, so that they never read or change a real Start
 * Menu. Call it before StartMenu_Init.
 */
void StartMenu_SetRoots(const WCHAR *pszUserRoot, const WCHAR *pszCommonRoot);

/* Reads every group and item into an empty model. */
void StartMenu_Scan(PMMODEL *pm);

/* Reads the items of one group again. */
void StartMenu_RescanGroup(PMGROUP *pg);

/*
 * Adds what is in one folder to the group. With fAll that is everything
 * that is not hidden, folders too, and only shortcuts lose the end of
 * their name; "Report.doc" and "Report.pdf" can lie side by side.
 */
void StartMenu_ReadFolder(PMGROUP *pg, const WCHAR *pszDir, BOOL fAll);

/*
 * The group's folder in the user's own Start Menu, made if it is not
 * there yet. New and copied items go here.
 */
BOOL StartMenu_GetUserFolder(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut);

/*
 * A Startup folder, whose items start at sign-in: the one of all users,
 * or the user's own, which is made if it is not there.
 */
BOOL StartMenu_GetStartupFolder(BOOL fCommon, WCHAR *pszOut, UINT cchOut);

/* Makes the folder of a new group in the user's own Start Menu. */
BOOL StartMenu_CreateGroupFolder(const WCHAR *pszRel);

/*
 * The full path of a group's folder in the user's own Start Menu, or with
 * fCommon in the one all users share. FALSE if there is none there.
 */
BOOL StartMenu_FindFolder(const WCHAR *pszRel, BOOL fCommon, WCHAR *pszOut, UINT cchOut);

/* Whose Start Menu a file is in. */
#define WHOSE_NOBODYS   0   /* it is somewhere else, such as on the desktop */
#define WHOSE_YOURS     1
#define WHOSE_BOTH      2   /* the user's, and the same one is there for all users, unseen; see IsThereAlready */
#define WHOSE_EVERYONES 3
int  StartMenu_WhoseIs(const WCHAR *pszPath);

/* A folder inside the group's own, as it is on disk now, by the name its group has or would have. */
#define INSIDE_NOTHING  0
#define INSIDE_GROUP    1
#define INSIDE_UNKNOWN  2   /* Windows would not say; pszOut is empty */
int  StartMenu_LookInside(const PMGROUP *pg, WCHAR *pszOut, UINT cchOut);

/* TRUE for the groups Windows needs where they are: Main and Startup. */
BOOL StartMenu_IsFixed(const WCHAR *pszRel);

/*
 * TRUE for a group whose name Windows gives itself, in the language of the
 * user, whatever the folder is called. Accessories is one.
 */
BOOL StartMenu_IsNamedByWindows(const WCHAR *pszRel);
