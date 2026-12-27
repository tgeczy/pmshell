/*
 * GROUPORDER.H
 *   Which group comes first where the user picks one: in the list on F6
 *   and on the Window menu, and for the keys to the next group. By name, or those that are opened most often
 *   before the others. Main is always the first.
 *
 *   Only these follow the choice. The arrow keys go from one
 *   minimized group to the next by name, whatever is chosen: an order
 *   that changes under the keyboard is worse than none.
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
