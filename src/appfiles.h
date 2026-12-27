/*
 * APPFILES.H
 *   Files and addresses that an app of the Microsoft Store opens, such as
 *   a song in Media Player or ms-settings:display.
 *
 *   An app needs its host before it is asked for, see apphost.h. Without
 *   it Windows waits a long time and then says that the app did not start
 *   in the required time, so whatever is opened is looked at first.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * TRUE if Windows would open this with an app that needs the host. FALSE
 * for desktop programs that come from the Store, such as Terminal. A
 * shortcut counts as what it leads to. Reached through g_sysint only.
 */
BOOL AppFiles_NeedHost(const WCHAR *pszWhat);
