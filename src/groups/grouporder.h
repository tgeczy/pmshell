/*
 * GROUPORDER.H
 *   Which group comes first wherever there are groups: in the list on F6,
 *   on the Window menu, among the icons in the workspace (see icons.h) and
 *   for the keys to the next group. By name, or those that are opened most
 *   often before the others, with Main always the first; or in an order
 *   the user has made.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* The orders, as the settings keep them. */
enum { GROUPS_BYNAME, GROUPS_BYVISITS, GROUPS_BYHAND };

/* All the groups of g_model in the chosen order, with room for one more. Free it with Mem_Free; NULL if there is no memory. */
PMGROUP **GroupOrder_Make(void);

/*
 * One place up or down. The order there is becomes the user's own with
 * that. FALSE if the group is at the end already. Nothing is written down
 * before GroupOrder_Save.
 */
BOOL GroupOrder_Move(PMGROUP *pg, BOOL fUp);

/* Writes the order down. FALSE if that could not be done. */
BOOL GroupOrder_Save(void);

/*
 * The order as it is now, to go back to it. It knows the groups by their
 * folders, so they may be read again meanwhile. Free it with Mem_Free.
 */
typedef struct KEPTORDER KEPTORDER;
KEPTORDER *GroupOrder_Keep(void);

/*
 * The order is as it was then. If a group has another folder since, pszOld
 * and pszNew say which; else they are NULL.
 */
void GroupOrder_PutBack(const KEPTORDER *pko, const WCHAR *pszOld, const WCHAR *pszNew);

/* The folder of the group after this one, or before it if it is the last. Main is always there and always first. */
void GroupOrder_GetNeighbour(const PMGROUP *pg, WCHAR *pszRel, UINT cchRel);

/* The user has opened this group. */
void GroupOrder_CountVisit(PMGROUP *pg);

/*
 * Puts the first groups at the end of the Window menu, as many as the
 * settings say, in place of those of the last time.
 */
void GroupOrder_FillMenu(HMENU hMenu, const PMGROUP *pgCurrent);

/* The group behind an entry of the Window menu, or NULL. */
PMGROUP *GroupOrder_FromMenu(UINT id);
