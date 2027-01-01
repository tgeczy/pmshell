/*
 * ACTIONS.H
 *   The "Actions" toolbar: the tray icons, the notifications, the Desktop
 *   and the little house that goes back to the Main group. The first two are
 *   there only when PMShell is the shell; beside Explorer they are
 *   Explorer's.
 *
 *   It is one stop for the Tab key. On it the arrow keys go from button
 *   to button, round and round, and Enter or Space presses.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

BOOL Actions_Create(HWND hwndFrame, HFONT hFont);

/* Puts it at x with a row height of cyRow; returns its width. With fWords each button has a word beside its picture. */
int  Actions_Layout(int x, int y, int cyRow, BOOL fWords);

/* How wide it is with the words. */
int  Actions_GetWidthWithWords(void);

/* The two buttons of the notification area come or go. */
void Actions_ShowTray(BOOL fShow);

/* There is a button for the desktops while there is more than one, and it says which one this is. */
void Actions_UpdateDesks(void);

BOOL Actions_HasFocus(void);

/* After a menu: if the keyboard is on a button, which one. */
void Actions_TellFocus(void);
void Actions_Focus(void);

/* A key pressed on the toolbar; TRUE if it was acted on. */
BOOL Actions_OnKey(UINT vkKey);

/* Width and height of the pictures on the bar. */
int Actions_GetPictureSize(void);

/* The window is on a screen with another scale: its pictures are loaded in the new size. */
void Actions_OnNewDpi(void);
