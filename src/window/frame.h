/*
 * FRAME.H
 *   The main window: the menu, the bar under it and the MDI client that
 *   holds the group windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* If PMShell is running already, brings it forward and returns TRUE. One that does not answer is ended. */
BOOL Frame_ActivatePrevious(void);

/* The frame of the PMShell that runs, this one or another; NULL if there is none. */
HWND Frame_Find(void);

/* Closes PMShell and starts it again. */
void Frame_Restart(void);

/* Shows the groups and what is behind them as the settings, the colours of Windows and the screen call for now. */
void Frame_UpdateLooks(void);

/* On coming to the front the keyboard goes to the current group, not to where it was. */
void Frame_ForgetFocus(void);

/* Or to this control of the frame. */
void Frame_SetFocusFor(HWND hwndControl);

/* Something is under way that holds on to groups and items, so they stay where they are until it is over. */
void Frame_Hold(BOOL fHold);

/* Makes the frame, hidden, with its bar and MDI client. */
BOOL Frame_Create(void);

/* Shows the frame where it was left. */
void Frame_Show(void);
