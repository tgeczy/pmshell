/*
 * ITEMORDER.H
 *   Which item comes first in a group. Each group has an order of its own:
 *   by name, by name from Z to A, those opened most often first, or as the
 *   user has put them. The places of Windows on the Desktop, such as the
 *   Recycle Bin, are before the others in all of them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* The orders, as the settings keep them, and as the entries of the menu follow each other. */
enum { ITEMS_BYNAME, ITEMS_BYNAMEBACK, ITEMS_BYOPENED, ITEMS_BYHAND, ITEMS_ORDERS };

/* The one that holds for the group. */
int  ItemOrder_Get(const PMGROUP *pg);

/* Puts the items in the order of their group, all but the places. */
void ItemOrder_Sort(PMGROUP *pg);

/* Another order for the group, from now on. Its items are not moved yet. */
void ItemOrder_Set(const PMGROUP *pg, int nOrder);

/*
 * One place up or down. The order there is becomes the user's own with
 * that. Returns the new place, or -1 if the item is at the end already.
 */
int  ItemOrder_Move(PMGROUP *pg, int iItem, BOOL fUp);

/* The user has opened this item, from wherever. */
void ItemOrder_CountOpened(const WCHAR *pszPath);

/* An item has another name: it keeps its place, and how often it was opened. */
/* How often it was opened is known by its path, which is another one now. */
void ItemOrder_MoveOpened(const WCHAR *pszPath, const WCHAR *pszNewPath);

void ItemOrder_OnRenamed(const PMGROUP *pg, const WCHAR *pszPath, const WCHAR *pszNewPath);
