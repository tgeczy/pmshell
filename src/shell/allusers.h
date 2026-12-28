/*
 * ALLUSERS.H
 *   PMShell as the shell of every account on this computer: the value that
 *   logonreg.h writes for one user is written for each of them, and for the
 *   accounts that are still to come. Reached through g_sysint only.
 *
 *   Windows has one value for the whole machine as well, but Explorer looks
 *   at it to know whether it is the shell. With PMShell named there it shows
 *   no desktop and no taskbar to anybody, not even when PMShell has failed;
 *   seen on Windows 7, and read in the program of Windows 11. This way
 *   Explorer is always there to go back to, for one account or for all.
 *
 *   It takes the rights of an administrator; see adminjob.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* What PMShell was made everybody's shell with; FALSE if it was not. Anybody may ask. */
BOOL AllUsers_GetShell(WCHAR *pszCommand, UINT cchCommand);

/*
 * Makes it the shell of all accounts from their next sign-in on; NULL gives
 * Explorer back to those that have PMShell. An account with a shell of
 * another kind is left alone. FALSE if one could not be reached.
 */
BOOL AllUsers_SetShell(const WCHAR *pszCommand);
