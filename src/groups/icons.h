/*
 * ICONS.H
 *   The minimized groups, which lie below the open ones as icons.
 *
 *   The workspace shows the same groups as the Window menu: the first ones
 *   in the order of the settings, as many as the settings say. The list on
 *   F6 has all of them. A group that is not among the first is shown while
 *   it is the current one, because the keyboard is on it.
 *
 *   The icons lie in one row in that order, see iconrow.h, and the keys go
 *   through them in the same order. Windows would show a minimized window
 *   as a bar with a word or two of its name and lay open ones over it, and
 *   it takes no other size for it. So the windows themselves are hidden and
 *   stay what they are in all else: one of them can be the current group,
 *   and the keyboard is on the MDI client then. The row only shows which.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* To the frame: do it now. */
#define WM_UPDATEICONS  (WM_APP + 5)

BOOL Icons_Create(HWND hwndFrame);

/* The room for all groups in the frame: the open ones are in the upper part, the row below. */
void Icons_Layout(const RECT *prc);

/* The sizes of Windows are others now. */
void Icons_OnNewSizes(void);

/* The colour behind them is another now. */
void Icons_Repaint(void);

/* The group at this point of the screen, or NULL. */
PMGROUP *Icons_FromPoint(POINT pt);

/* Where a menu of this group opens: in the middle of its icon, on the screen. */
void Icons_GetPoint(const PMGROUP *pg, POINT *ppt);

/*
 * Shows, hides and places the icons, after anything they depend on has
 * changed: the current group, the settings, the size of the workspace.
 */
void Icons_Update(void);

/* The same a moment later, from within a message about a group window. */
void Icons_UpdateSoon(void);

/*
 * Looks at a message before the accelerators do. While the current
 * group is minimized the keyboard is on the MDI client, which does
 * nothing with it; there the arrow keys, Home, End and letters move
 * between the icons, as they move between the items inside a group, and
 * never into a group that is open. TRUE if the message was acted on and
 * is to be dropped.
 */
BOOL Icons_PreTranslate(const MSG *pmsg);

/* To the next icon, or the one before, going round; also from a group that is open. FALSE if no other is shown. */
BOOL Icons_Step(BOOL fBack);
