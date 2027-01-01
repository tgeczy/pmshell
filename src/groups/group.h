/*
 * GROUP.H
 *   One group window: an MDI child that holds a standard list view of
 *   the group's items.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

BOOL GroupWnd_Register(void);

/* Makes the window of a group, minimized or open. */
HWND GroupWnd_Create(PMGROUP *pg, BOOL fMinimized);

/* The group a window shows; NULL if it is no group window. */
PMGROUP *GroupWnd_FromWindow(HWND hwnd);

/* GS_* as the window stands now. */
int  GroupWnd_GetState(const PMGROUP *pg);

/* Index of the selected item, or -1 if the group is an icon or empty. */
int  GroupWnd_GetSelection(const PMGROUP *pg);

/* The item the user was on last, or will be on, also while the group is minimized. */
int  GroupWnd_GetChosen(const PMGROUP *pg);

/* Writes down in the group where its window is, for the next one made for it. */
void GroupWnd_NotePlace(PMGROUP *pg);

/* Selects an item, if the group is open. */
void GroupWnd_Select(PMGROUP *pg, int iItem);

/* Fills the list again after the group's items changed. */
void GroupWnd_Refresh(PMGROUP *pg);

/* The same, and the user is on this item then. */
void GroupWnd_RefreshOn(PMGROUP *pg, int iItem);

/* The settings, the colours of Windows or the scaling of the screen are others: all groups show it at once. */
void GroupWnd_UpdateLooks(void);
/* So many items from iFirst on are new in the group. The user stays on the same one, and a screen reader hears nothing. */
void GroupWnd_InsertItems(PMGROUP *pg, UINT iFirst, UINT cItems);

/* The user has chosen another picture. */
void GroupWnd_UpdateIcon(PMGROUP *pg);

/* The same picture in the size of a program; it belongs to the group. */
HICON GroupWnd_GetLargeIcon(PMGROUP *pg);

/* Two items beside each other have changed places in the group; the one that was on iFrom is the one the user is on. */
void GroupWnd_SwapItems(PMGROUP *pg, int iFrom, int iTo);

/* Puts the keyboard on the list, or for a minimized group on the MDI client. */
void GroupWnd_TakeFocus(PMGROUP *pg);

/* The menu of the selected item, or of the group while it is minimized; lParam is WM_CONTEXTMENU's. */
void GroupWnd_ShowMenu(PMGROUP *pg, LPARAM lParam);

/* Where a menu from the keyboard comes up: on the selected item, or the icon of a minimized group. */
void GroupWnd_GetMenuPoint(const PMGROUP *pg, POINT *ppt);
