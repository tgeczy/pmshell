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

#include "model.h"

/*
 * TRUE if Rename, Delete and Properties are about the current group and not about
 * an item in it: it is minimized, or open with nothing in it.
 */
BOOL Groups_IsMeant(void);

/* Makes a new, empty group. */
void Groups_New(HWND hwndOwner);

/*
 * These two read the Start Menu again when they have done something, or
 * tried to: no PMGROUP from before may be used after them. The current
 * group stays current, unless it is the one that was deleted.
 */

/* Asks for another name for a group. The group under its new name, or NULL if it has none. */
PMGROUP *Groups_Rename(HWND hwndOwner, PMGROUP *pg);

/* Deletes a group and what is in it, after asking: to the Recycle Bin, or for good. */
void Groups_Delete(HWND hwndOwner, PMGROUP *pg, BOOL fForever);
