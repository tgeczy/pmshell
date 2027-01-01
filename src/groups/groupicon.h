/*
 * GROUPICON.H
 *   The picture of a group: on its window, on its icon and in the list on
 *   F6. PMShell chooses one by the name of the group; the user can choose
 *   another, from those it has or out of any file.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* The small picture of the group; the caller destroys it. NULL if there is no memory. */
HICON GroupIcon_Load(const PMGROUP *pg, int cx);

/* The picture PMShell chooses, IDI_*. */
UINT GroupIcon_GetOwn(const PMGROUP *pg);

/* "Change Group Icon". */
void GroupIcon_Choose(HWND hwndOwner, PMGROUP *pg);
