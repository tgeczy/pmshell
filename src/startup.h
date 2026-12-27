/*
 * STARTUP.H
 *   Starting the programs that start with Windows. Explorer does this when
 *   it is the shell; when PMShell is, PMShell has to.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* For the frame, when what is to run once has. */
#define WM_STARTUPGOON  (WM_APP + 7)

/*
 * Starts them all. First, on a thread and one after the other, what an
 * installation has left in the RunOnce keys to be done after a restart;
 * then, unless Shift is held down, the Run keys and the two Startup folders.
 */
void Startup_RunAll(void);

/* WM_STARTUPGOON has come: the rest. */
void Startup_GoOn(void);
