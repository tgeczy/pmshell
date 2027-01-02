/*
 * DIALOGS.H
 *   The small dialogs that ask the user for something.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

#define COMMAND_CCH     1024

/*
 * Asks for the name of a group, or of something else if idsLabel is not 0
 * and says so; idsTitle names the dialog. pszName holds the name to begin
 * with, or "". FALSE if the user gave up.
 */
BOOL Dlg_AskName(HWND hwndOwner, UINT idsTitle, UINT idsLabel, WCHAR *pszName, UINT cchName);

/*
 * Asks which group an item goes to; idsTitle names the dialog. The group
 * the item is in is left out. NULL if the user gave up.
 */
PMGROUP *Dlg_PickGroup(HWND hwndOwner, UINT idsTitle, const PMGROUP *pgExclude);

/*
 * Shows every group with how it stands, "current", "open" or
 * "minimized", and asks which one to go to. It starts on the current
 * group. The groups can be sorted, renamed and deleted there as well,
 * so no PMGROUP from before may be used after it. NULL if the user gave up.
 */
PMGROUP *Dlg_ChooseGroup(HWND hwndOwner, const PMGROUP *pgCurrent);

/*
 * The user goes to another part of PMShell while that list is open, which
 * holds all of it: it closes, and a new order in it is kept. FALSE if it is
 * not open, or has a question of its own open. Nothing can be shown before
 * it is gone, so what was asked for has to be posted again.
 */
BOOL Dlg_LeaveGroups(void);
