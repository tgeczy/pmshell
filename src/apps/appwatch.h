/*
 * APPWATCH.H
 *   Microsoft's host of the apps, see apphost.h, is there only while an app
 *   needs it: with what it brings it takes some hundred megabytes, and none
 *   of it goes by itself. This starts it when an app waits for it that
 *   another program has opened, see appwait.h, and ends it when no app is
 *   open any more. The user can choose on F3 that it stays, for apps that
 *   go on in the background.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The host is ended when it has been idle at this many ticks: an app may be about to show its window. */
#define APPWATCH_IDLE_TICKS     15

/* So long is the window of an app waited for, to bring it to the front: 30 seconds. */
#define APPWATCH_FRONT_TICKS    75

/* When PMShell is the shell. */
void AppWatch_Start(void);

/* Opens an app, or Settings, as g_sysint.OpenApp does, and sees to it that its window comes to the front. */
void AppWatch_Open(const WCHAR *pszApp);

/* The frame's WM_TIMER; FALSE if the timer is not this one. */
BOOL AppWatch_OnTimer(UINT_PTR idTimer);
