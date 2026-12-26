/*
 * STARTUP.H
 *   Starting the programs that start with Windows. Explorer does this when
 *   it is the shell; when PMShell is, PMShell has to.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Starts them all: the Run keys, then the two Startup folders. */
void Startup_RunAll(void);
