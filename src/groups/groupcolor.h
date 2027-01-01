/*
 * GROUPCOLOR.H
 *   The colour behind the items of a group. Each group can have its own;
 *   without one it is the colour of windows, as Windows has it.
 *
 *   Whatever is drawn in a group window asks here for both, the colour
 *   behind and the one for text, so that the text can always be read.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Reads what the settings have for this group; before its window is made. */
void GroupColor_Read(PMGROUP *pg);

/* TRUE if it has a colour of its own, and that is shown. */
BOOL GroupColor_IsOwn(const PMGROUP *pg);

/* Sets both colours for drawing text there. Returns the brush for what is behind; it is never deleted. */
HBRUSH GroupColor_Take(const PMGROUP *pg, HDC hdc);

/* Gives them to the list of the group: after it is made, and after anything has changed. */
void GroupColor_Apply(const PMGROUP *pg);

/* "Group Background Color". */
void GroupColor_Choose(HWND hwndOwner, PMGROUP *pg);
