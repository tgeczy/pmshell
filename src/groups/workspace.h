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

/* Writes to the settings which groups are open and which one is current; and where their windows are. */
void Workspace_SaveStates(void);
void Workspace_SaveWindows(void);

/*
 * From one workspace with a name to another, see workspaces.h: what there
 * is is written down and its windows go, but the groups are still known;
 * and then those of the one the settings use now come.
 */
void Workspace_Leave(void);
void Workspace_Enter(void);

/* The current group, or NULL if there is none. */
PMGROUP *Workspace_GetActive(void);

/* The group of programs that was open last: not the Desktop, not the search results. Main if there was none. */
PMGROUP *Workspace_GetPrograms(void);

/* Opens a group, makes it current and, if iItem is not -1, selects an item. */
void Workspace_OpenGroup(PMGROUP *pg, int iItem);

/*
 * Goes to the list of the next group, or the one before, round and
 * round in the order of the list on F6. A minimized group is opened
 * for as long as the user is on it and put away when they go on; it is
 * no visit.
 */
void Workspace_Step(BOOL fBack);

/* Ctrl+F4: the group becomes an icon, and the window used before it is current again. With none open, the icon is. */
void Workspace_PutAway(PMGROUP *pg);

/*
 * Ctrl+Tab: to the window used last before this one, and on to the others; with Shift the other way.
 * With no other open, to the names of the minimized groups, and round those. With groups that take each other's place (F3), the same as Workspace_Step.
 */
void Workspace_StepOpen(BOOL fBack);

/* Takes Ctrl+Tab, and Ctrl+W, which is Ctrl+F4 by another name. TRUE if the message was one of them. */
BOOL Workspace_PreTranslate(const MSG *pmsg);

/* As Workspace_OpenGroup, for a group the user asked for by itself; it counts as a visit. */
void Workspace_VisitGroup(PMGROUP *pg);

/* Puts the keyboard where it belongs in the current group. */
void Workspace_FocusActive(void);

/*
 * Tells a screen reader which group is current when that group is
 * minimized. The keyboard is then on the MDI client, which has no name
 * of its own, so the client is given the group's.
 */
void Workspace_DescribeActive(void);

/* The same once more, as the workspace has another name. */
void Workspace_DescribeAgain(void);

/* If groups take the place of each other, the current one is the only one that is open. */
void Workspace_KeepOne(void);
