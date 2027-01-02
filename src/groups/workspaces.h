/*
 * WORKSPACES.H
 *   Workspaces with a name, such as Work: each shows the groups chosen for
 *   it, with an order, open windows and places of its own. The first one,
 *   Default, has every group there is. Main and the Desktop are in all of
 *   them: the little house and Show Desktop lead there.
 *
 *   A group that another workspace does not show is not gone: Find finds
 *   what is in it, and the keys of its items work.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/*
 * They are numbered from 1, which has every group and is Home unless the
 * user calls it something else, and a number is free again when its
 * workspace is deleted. The settings know each by this number, which it
 * keeps. The user sees its place, which is that of the key with Ctrl and can
 * be changed; Home always has the first.
 */
#define WORKSPACE_DEFAULT   1
#define WORKSPACES_MAX      10
#define WORKSPACE_CCH       64

/* At start: the one the user was in last. */
void Workspaces_Load(void);

/* They have been turned on or off on F3. Off, there is the first one only, and nothing is said of any; the rest waits. */
void Workspaces_OnSetting(void);

/* TRUE if the user has made any, also while they are off. */
BOOL Workspaces_HasOthers(void);

UINT Workspaces_Current(void);

/* The name of a workspace; "" if there is none with this number. */
void Workspaces_GetName(UINT n, WCHAR *pszOut, UINT cchOut);

/* TRUE if the workspace the user is in shows the group. */
BOOL Workspaces_Shows(const PMGROUP *pg);

/* The group comes in, or goes out, of the one the user is in. The windows are not changed yet. */
void Workspaces_PutIn(const WCHAR *pszRel);
void Workspaces_TakeOut(const WCHAR *pszRel);

/* The commands of the Workspace menu. */
void Workspaces_New(HWND hwndOwner);
void Workspaces_ChooseGroups(HWND hwndOwner);
void Workspaces_Rename(HWND hwndOwner);
void Workspaces_Delete(HWND hwndOwner);
void Workspaces_ChooseOrder(HWND hwndOwner);

/* All but Home, as they stand now, and how they are to stand. panOrder has WORKSPACES_MAX; returns how many there are. */
UINT Workspaces_GetOrder(UINT *panOrder);
void Workspaces_SetOrder(const UINT *panOrder, UINT c);

/* To another workspace. The user is told where they are now, a few seconds later; or that there is none with this number. */
void Workspaces_Go(UINT nPlace);

/* What the place with the minimized groups is called: "Work workspace, visible groups". */
void Workspaces_GetViewName(WCHAR *pszOut, UINT cchOut);

/*
 * Delete on a group: takes it out of the workspace. FALSE in the first one,
 * where it is to be deleted. pszTold gets what to tell the user, or "".
 */
BOOL Workspaces_TakeOutGroup(HWND hwndOwner, const PMGROUP *pg, WCHAR *pszTold, UINT cchTold);

/* Puts the names at the end of the Workspace menu, in place of those of the last time. */
void Workspaces_FillMenu(HMENU hMenu);
