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

/* They are numbered from 1, which is Default, and a number is free again when its workspace is deleted. */
#define WORKSPACE_DEFAULT   1
#define WORKSPACES_MAX      9
#define WORKSPACE_CCH       64

/* At start: the one the user was in last. */
void Workspaces_Load(void);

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

/* To another workspace. The user is told where they are now, a few seconds later; or that there is none with this number. */
void Workspaces_Go(UINT n);

/* What the place with the minimized groups is called: "Work workspace, visible groups". */
void Workspaces_GetViewName(WCHAR *pszOut, UINT cchOut);

/* Delete on a group: takes it out of a workspace with a name. FALSE in Default, where it is to be deleted. */
BOOL Workspaces_TakeOutGroup(HWND hwndOwner, const PMGROUP *pg);

/* Puts the names at the end of the Workspace menu, in place of those of the last time. */
void Workspaces_FillMenu(HMENU hMenu);
