/*
 * WORKSPACEDLG.H
 *   "Groups in This Workspace..." on the Workspace menu: every group there
 *   is, with a check box. And "Order of Workspaces...".
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* TRUE if other groups have been chosen for the workspace the user is in. */
BOOL WorkspaceDlg_Show(HWND hwndOwner);

/* The user puts them in another order, and so gives each the number of its key. */
void WorkspaceDlg_Order(HWND hwndOwner);
