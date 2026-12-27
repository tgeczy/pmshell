/*
 * WINX.H
 *   The menu on Windows+X, from Windows 8 on.
 *
 *   Its entries are shortcuts in a folder of the user's, which Explorer
 *   shows from the last one to the first. We read the same folder, so the
 *   menu has the entries the user knows, and those they have put there.
 *   An entry that only Explorer could answer goes to what PMShell has for
 *   it: Run, Search, File Explorer, the desktop, and leaving Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Where the shortcuts, those for new accounts and Windows Terminal are, in place of the real ones; for the tests. */
void WinX_SetFolder(const WCHAR *pszFolder, const WCHAR *pszDefault, const WCHAR *pszTerminal);

/* TRUE if this Windows has such a folder. Windows 7 and older do not. */
BOOL WinX_IsThere(void);

/* Shows the menu over whatever program is in front, and does what is chosen. Shown already, it closes. */
void WinX_Show(void);
