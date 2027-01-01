/*
 * LOGONREG.H
 *   What the registry holds about signing in: which program is the user's
 *   shell, and which programs start with Windows. Reached through
 *   g_sysint only. The registry's other part is in openreg.h.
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

/*
 * Marks the programs that start with Windows as started, the way Explorer
 * does it. Without the mark Explorer, or Microsoft's host of the apps,
 * would start them a second time in the same session. It goes by itself
 * when the user signs out.
 */
void LogonReg_ClaimStartup(void);

/* TRUE if somebody has switched off locking this computer: then there is no use in offering it. */
BOOL LogonReg_IsLockOff(void);

/* TRUE unless the user has switched off this item of a Startup folder in Task Manager. */
BOOL LogonReg_IsStartupItemOn(BOOL fCommon, const WCHAR *pszFileName);

/*
 * Starts what the RunOnce keys hold and takes it out of them: how an
 * installation ends after a restart.
 */
BOOL LogonReg_HasRunOnce(void);
void LogonReg_RunOnce(BOOL (*pfnStart)(const WCHAR *pszCommand));
