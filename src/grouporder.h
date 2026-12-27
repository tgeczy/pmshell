/*
 * GROUPORDER.H
 *   Which group comes first wherever there are groups: in the list on F6,
 *   on the Window menu, among the icons in the workspace (see icons.h) and
 *   for the keys to the next group. By name, or those that are opened most
 *   often before the others. Main is always the first.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* The two orders, as the settings keep them. */
enum { GROUPS_BYNAME, GROUPS_BYVISITS };

/* All the groups of g_model in the chosen order, with room for one more. Free it with Mem_Free; NULL if there is no memory. */
PMGROUP **GroupOrder_Make(void);

/* The user has opened this group. */
void GroupOrder_CountVisit(PMGROUP *pg);

/*
 * Puts the first groups at the end of the Window menu, as many as the
 * settings say, in place of those of the last time.
 */
void GroupOrder_FillMenu(HMENU hMenu, const PMGROUP *pgCurrent);

/* The group behind an entry of the Window menu, or NULL. */
PMGROUP *GroupOrder_FromMenu(UINT id);
