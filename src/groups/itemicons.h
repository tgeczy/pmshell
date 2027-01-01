/*
 * ITEMICONS.H
 *   The pictures of the items, in the size that is chosen on F3.
 *
 *   Windows keeps lists with the pictures of all files, in a few sizes,
 *   and one list costs the same for one group as for a hundred. So a list
 *   of Windows' own is taken wherever one has the size. For the others, on
 *   Windows 2000 for the large ones as well, a group gets a list of its
 *   own, with nothing in it but its items.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* So many pixels they are wide and high now, on the screen PMShell is on. */
int ItemIcons_GetSize(void);

/*
 * The list with that size. *pfOwn is TRUE for one made for the caller, with
 * room for so many: the caller puts the pictures in and destroys it.
 */
HIMAGELIST ItemIcons_Open(UINT cItems, BOOL *pfOwn);

/* The number of an item's picture: it is added to the caller's own list, or with NULL is that in all lists of Windows. */
int ItemIcons_GetIndex(HIMAGELIST himlOwn, const WCHAR *pszPath);
