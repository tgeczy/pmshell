/*
 * TOOLBAR.H
 *   The bar under the menu: the "Show all groups" button, the main
 *   actions (actions.h) and the search box. It also carries the Tab key round the frame, which is not a
 *   dialog and so has no Tab of its own: from the group's list to the
 *   button, to the actions, to the search box, and back to the list.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Makes the bar's controls as children of the frame. */
BOOL Toolbar_Create(HWND hwndFrame);

/* Lays the bar out across the top of the frame; returns its height. */
int  Toolbar_Layout(int cxFrame);

/* Looks at a message before the accelerators do; returns KEY_*. */
int  Toolbar_PreTranslate(const MSG *pmsg);
