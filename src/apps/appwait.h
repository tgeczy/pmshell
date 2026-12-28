/*
 * APPWAIT.H
 *   Apps of the Microsoft Store that wait for a window.
 *
 *   Any program can open a file that belongs to such an app: Explorer, a
 *   browser, a mail program. Without its host, see apphost.h, the app then
 *   runs but has no window, and after a long wait Windows says that it did
 *   not start in the required time. PMShell is not asked, so it looks for
 *   apps in that state. Once the host is there and the app is asked for
 *   again, it goes on with what it was opened for.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * TRUE if an app waits, with what AppHost_OpenApp opens it by. Each is told
 * of at once, and with *pfLong once more if it is still awake when most work
 * in the background would be done; then not until it has slept or ended. To
 * be called every now and then, also while the host runs: that is how it
 * knows the apps that have their windows already. Reached through g_sysint
 * only.
 */
BOOL AppWait_Find(WCHAR *pszApp, UINT cchApp, BOOL *pfLong);
