/*
 * APPHOST.H
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 *   They cannot run by themselves: something has to give them their
 *   windows, and that is Explorer. From Windows 11 24H2 on Microsoft has
 *   a smaller program that does it too, ShellAppRuntime.exe. It takes the
 *   shell window for itself, so whoever asks who is the shell has to
 *   know it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* TRUE if a program with this file name is the host. */
BOOL AppHost_IsProgram(const WCHAR *pszFileName);

/* TRUE if the window is the host's. */
BOOL AppHost_Owns(HWND hwnd);

/* TRUE if this Windows has the host. */
BOOL AppHost_IsThere(void);

/* Sent to the frame when an app could not be opened. */
#define WM_APPFAILED    (WM_APP + 4)

/* What Settings is opened by. The name of a page may follow. */
#define APP_SETTINGS    L"ms-settings:"

/*
 * Opens an app on a thread of its own, starting the host first if there
 * is nothing yet to give the app a window. The host then stays until it is
 * ended, see appwatch.h. Where Windows has no host the Control Panel opens
 * for Settings, at the page that is most like the one asked for. If all fails the frame gets WM_APPFAILED.
 * Asked for an app that is on its way already, it does nothing.
 *
 * The host also brings Microsoft's Start menu, which opens on the Windows
 * key and does not let go of the keyboard; winkey.c keeps it shut.
 */
void AppHost_OpenApp(const WCHAR *pszApp);

/*
 * TRUE if the host runs and no app has been asked for in the last few
 * seconds. Never while Explorer is the one that gives apps their windows.
 */
BOOL AppHost_IsIdle(void);

/*
 * Ends the host and the programs it has brought with it, on a thread of
 * its own; if an app has been asked for in the meantime, it does nothing.
 * With fNow it ends them in any case, and returns when that is done.
 */
void AppHost_End(BOOL fNow);
