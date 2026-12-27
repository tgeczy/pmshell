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
 * Asks for the name of a group; idsTitle names the dialog. pszName holds
 * the name to begin with, or "". FALSE if the user gave up.
 */
BOOL Dlg_NameGroup(HWND hwndOwner, UINT idsTitle, WCHAR *pszName, UINT cchName);

/* Asks for the name and the command line of a new item. */
BOOL Dlg_NewItem(HWND hwndOwner, WCHAR *pszName, UINT cchName, WCHAR *pszCommand, UINT cchCommand);

/*
 * Asks which group an item goes to; idsTitle names the dialog. The group
 * the item is in is left out. NULL if the user gave up.
 */
PMGROUP *Dlg_PickGroup(HWND hwndOwner, UINT idsTitle, const PMGROUP *pgExclude);

/*
 * Shows every group with how it stands, "current", "open" or
 * "minimized", and asks which one to go to. It starts on the current
 * group. NULL if the user gave up.
 */
PMGROUP *Dlg_ChooseGroup(HWND hwndOwner, const PMGROUP *pgCurrent);
