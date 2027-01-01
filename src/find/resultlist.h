/*
 * RESULTLIST.H
 *   The list in the window of search results: one below the other, in the
 *   order of how well they fit, and not as icons side by side. The names
 *   of settings are whole sentences, and a line that says "Settings (12)"
 *   parts what is above it from what is below only if it is a line.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Empty, as large as the group's window. */
HWND ResultList_Create(HWND hwndGroup, const WCHAR *pszName);

/* The names take all the width there is. Call it when the size or the number of lines has changed. */
void ResultList_Fit(HWND hwndList);

/* The picture of an item in the system's image list; -1 for a program, which is found as in any group. */
int  ResultList_GetIcon(const PMITEM *pi);

/* NM_CUSTOMDRAW of the list. */
LRESULT ResultList_Draw(NMLVCUSTOMDRAW *pcd, const PMGROUP *pg);

/* LVN_KEYDOWN of the list: in one column, Left and Right would be dead keys. */
void ResultList_OnKey(HWND hwndList, UINT vkKey);
