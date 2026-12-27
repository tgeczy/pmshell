/*
 * APPWATCH.H
 *   Ends Microsoft's host of the apps, see apphost.h, when no app is open
 *   any more. With what it brings it takes some hundred megabytes, and
 *   none of it goes by itself.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* While PMShell is the shell. */
void AppWatch_Start(void);
void AppWatch_Stop(void);

/* The frame's WM_TIMER; FALSE if the timer is not this one. */
BOOL AppWatch_OnTimer(UINT_PTR idTimer);
