/*
 * APPHOST.H
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 *   They cannot run by themselves: something has to give them their
 *   windows, and that is Explorer. Microsoft has a smaller
 *   program that does it too, ShellAppRuntime.exe: every Windows 11, and
 *   Windows 10 1809 and 20H2 to 22H2 with the updates since the middle of
 *   2022. Older ones do not have it, so it is looked for, not reckoned. It takes the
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

typedef enum APPHOSTSTATE {
    APPHOST_GONE,
    APPHOST_COMING,     /* an app is being opened, and the host is started for it */
    APPHOST_UP          /* also when Explorer is the one that gives apps their windows */
} APPHOSTSTATE;

APPHOSTSTATE AppHost_GetState(void);

/* TRUE for the programs that come with the host and are no apps of their own. */
BOOL AppHost_IsHelper(const WCHAR *pszFileName);

/* Sent to the frame when an app could not be opened. */
#define WM_APPFAILED    (WM_APP + 4)

/* To the frame, with TRUE in wParam before the host starts and with FALSE when it has gone: see Desks_HoldKeys. */
#define WM_HOSTKEYS     (WM_APP + 15)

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

/* The same for an app that another program has opened and that waits for its window. The frame never gets WM_APPFAILED. */
void AppHost_HelpApp(const WCHAR *pszApp);

/*
 * TRUE if the user has to be told that an app did not open. Windows also
 * says so of one that took its time and is there, so its word is not
 * enough: dwError is what Windows said, fCome that an app has come up since.
 */
BOOL AppHost_MustTell(BOOL fHelped, DWORD dwError, BOOL fCome);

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

/*
 * For what needs the host without being an app: starts it if it is not
 * there, which takes its time, and keeps it. The program in front stays
 * there. FALSE if it did not come. Let
 * go of it in either case; it then stays for dwKeep milliseconds more.
 */
BOOL AppHost_Hold(void);
void AppHost_LetGo(DWORD dwKeep);

/* TRUE if the user has been left on the desktop of the host, where there is nothing. */
BOOL AppHost_IsInFront(void);

/* TRUE while an app has been asked for and may still show its window. */
BOOL AppHost_IsAppComing(void);
