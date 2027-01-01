/*
 * WAITINGUPDATES.H
 *   Updates of Windows that wait for the computer to be shut down or
 *   restarted, and leaving Windows in the way that installs them.
 *
 *   Windows says so itself, through the interface its Update has for
 *   programs; nothing is searched for and nothing is downloaded. From
 *   Windows Vista on: before it there is no way to ask for it.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* TRUE if Windows has updates that are finished by the next shut down or restart. */
BOOL WaitingUpdates_Are(void);

/* Installs them, and shuts down or restarts. Nothing is forced. */
BOOL WaitingUpdates_Leave(BOOL fRestart);
