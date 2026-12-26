/*
 * APP.H
 *   The program as a whole: bringing it up, passing it one message, and
 *   taking it down. The real program and the tests both run on these
 *   three calls, so that a key pressed in a test goes down the very same
 *   path as a key pressed by a user.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Makes the frame and the group windows and shows them. FALSE if it could not. */
BOOL App_Init(void);

/*
 * Passes one message through the program. Each message is offered in
 * turn to the bar and its search box, to the workspace for the keys of
 * a minimized group, to the MDI client for its own keys (Ctrl+F6,
 * Ctrl+Tab, Ctrl+F4) and to the accelerators. What nobody takes is
 * translated, so that letters reach the lists and typing a name jumps
 * to it, and Alt with a letter opens a menu.
 */
void App_ProcessMessage(MSG *pmsg);

/* Closes the frame, if it is still there, and lets go of the system. */
void App_Shutdown(void);
