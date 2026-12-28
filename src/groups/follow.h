/*
 * FOLLOW.H
 *   The groups follow the disk: what an installation puts in the Start
 *   Menu, or another program on the Desktop, comes by itself. Nothing
 *   moves under the user's hands for it: only groups that have changed are
 *   shown anew, and while PMShell is in use, groups that come or go wait
 *   until the user turns to another program.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

void Follow_Start(void);

/* WM_DISKCHANGED has come. fBusy: a command is under way or a menu is open, so later. */
void Follow_OnChange(BOOL fBusy);

/* The user has gone to another program. */
void Follow_OnLeave(void);

/* A timer of the frame; TRUE if it was this one's. */
BOOL Follow_OnTimer(UINT_PTR idTimer);
