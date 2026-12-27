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

/* What Settings is opened by. */
#define APP_SETTINGS    L"ms-settings:"

/*
 * Opens an app on a thread of its own, starting the host first if there
 * is nothing yet to give the app a window. The host then stays: Windows
 * takes its end for the end of the shell. Where Windows has no host the
 * Control Panel opens for Settings. If all fails the frame gets WM_APPFAILED.
 * Asked for an app that is on its way already, it does nothing.
 *
 * The host also brings Microsoft's Start menu, which opens on the Windows
 * key and does not let go of the keyboard; winkey.c keeps it shut.
 */
void AppHost_OpenApp(const WCHAR *pszApp);
