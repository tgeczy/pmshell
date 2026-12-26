/*
 * LOGONREG.H
 *   What the registry holds about signing in: which program is the user's
 *   shell, and which programs start with Windows. The one place where
 *   PMShell reads or writes the registry; reached through g_sysint only.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The command line of this user's own shell; FALSE if there is none, and Explorer is the shell. */
BOOL LogonReg_GetShell(WCHAR *pszOut, UINT cchOut);

/* Makes a command line this user's shell from the next sign-in on; NULL gives Explorer back. */
BOOL LogonReg_SetShell(const WCHAR *pszCommand);

/*
 * The command lines of the Run keys, of the user and of the machine,
 * counted from 0. Returns FALSE after the last one. One the user has
 * switched off in Task Manager comes back empty.
 */
BOOL LogonReg_GetRunCommand(UINT iCommand, WCHAR *pszOut, UINT cchOut);

/* TRUE unless the user has switched off this item of a Startup folder in Task Manager. */
BOOL LogonReg_IsStartupItemOn(BOOL fCommon, const WCHAR *pszFileName);
