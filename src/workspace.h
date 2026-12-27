/*
 * WORKSPACE.H
 *   All the group windows together: making them from the Start Menu,
 *   making them again when it changed, and moving between them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Reads the Start Menu and makes a window for every group. */
void Workspace_Load(void);

/*
 * Reads the Start Menu again and makes the windows anew, each as it was
 * left. pszActiveRel, if given, names the group to make current, and
 * with fOpen to open as well.
 */
void Workspace_Reload(const WCHAR *pszActiveRel, BOOL fOpen);

/* Writes how each group window stands to the settings. */
void Workspace_SaveStates(void);

/* The current group, or NULL if there is none. */
PMGROUP *Workspace_GetActive(void);

/* Opens a group, makes it current and, if iItem is not -1, selects an item. */
void Workspace_OpenGroup(PMGROUP *pg, int iItem);

/*
 * Goes to the list of the next group, or the one before, round and
 * round in the order of the list on F6. A minimized group is opened
 * for as long as the user is on it and put away when they go on; it is
 * no visit.
 */
void Workspace_Step(BOOL fBack);

/* As Workspace_OpenGroup, for a group the user asked for by itself; it counts as a visit. */
void Workspace_VisitGroup(PMGROUP *pg);

/*
 * Looks at a message before the accelerators do. While the current
 * group is minimized the keyboard is on the MDI client, which does
 * nothing with it; there the arrow keys, Home, End and letters move
 * between the minimized groups, as they move between the items inside
 * one, and never into a group that is open. TRUE if the message was
 * acted on and is to be dropped.
 */
BOOL Workspace_PreTranslate(const MSG *pmsg);

/* Puts the keyboard where it belongs in the current group. */
void Workspace_FocusActive(void);

/*
 * Tells a screen reader which group is current when that group is
 * minimized. The keyboard is then on the MDI client, which has no name
 * of its own, so the client is given the group's.
 */
void Workspace_DescribeActive(void);
