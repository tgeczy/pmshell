/*
 * GROUPOPS.H
 *   The commands of the File menu that act on a whole group: a new one,
 *   another name, and deleting one.
 *
 *   A group is a folder of the Start Menu, the user's own, the one all
 *   users share, or both seen as one. Main is the Programs folder itself,
 *   and Windows looks for the Startup folder by its place, so those two
 *   keep their names and stay.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * TRUE if Delete and Properties are about the current group and not about
 * an item in it: it is minimized, or open with nothing in it.
 */
BOOL Groups_IsMeant(void);

/* Makes a new, empty group. */
void Groups_New(HWND hwndOwner);

/* Asks for another name for the current group. */
void Groups_Rename(HWND hwndOwner);

/* Deletes the current group and what is in it, to the Recycle Bin, after asking. */
void Groups_Delete(HWND hwndOwner);
