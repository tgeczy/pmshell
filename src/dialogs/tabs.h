/*
 * TABS.H
 *   A row of tabs in a dialog. All controls belong to the one dialog; those
 *   of the other tabs are hidden, and keep what was typed or chosen.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * pidFirst: the first control of each tab, in the order of the dialog
 * template, and then the first that is there on every tab. The names of the
 * tabs are the strings from idsFirst on. pfnShown is called whenever
 * another tab has come up. One dialog at a time.
 */
void Tabs_Begin(HWND hwndDlg, int idTabs, const int *pidFirst, UINT cTabs, UINT idsFirst, void (*pfnShown)(HWND));
void Tabs_End(void);

/* TRUE if the control belongs to the tab that is up. */
BOOL Tabs_IsUp(int idControl);

/* Brings up the tab of the control, and the keyboard to it. */
void Tabs_GoTo(int idControl);

/* WM_NOTIFY of the dialog. TRUE if it was about the tabs. */
BOOL Tabs_OnNotify(const NMHDR *pnm);

/* Ctrl+Tab, Ctrl+Shift+Tab, Ctrl+Page Down and Ctrl+Page Up, from any control. TRUE if it was one of them. */
BOOL Tabs_ProcessMessage(const MSG *pmsg);
