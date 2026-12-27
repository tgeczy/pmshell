/*
 * LOGON.H
 *   What Windows starts when the user signs in: Explorer alone, PMShell
 *   beside it, or PMShell in its place.
 *
 *   Beside Explorer, PMShell is started by a shortcut in the user's own
 *   Startup group, as any other program is. In its place, it is named as
 *   this user's shell in the registry. Neither needs administrator
 *   rights, and neither touches another account.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef enum LOGONCHOICE {
    LOGON_EXPLORER,     /* Windows as it comes */
    LOGON_PMSHELL,      /* PMShell opens beside Explorer */
    LOGON_SHELL         /* PMShell is the shell, see shell.h */
} LOGONCHOICE;

/* How Windows is told to start PMShell as the shell. */
#define LOGON_SHELLSWITCH   L"/shell"

LOGONCHOICE Logon_GetChoice(void);

/* FALSE on a Windows older than Vista, where a shell of one's own is untried. */
BOOL Logon_CanBeShell(void);

/* FALSE if PMShell is on a drive that may not be there at the next sign-in. */
BOOL Logon_IsOnFixedDrive(void);

/* Names this PMShell as the user's shell, and nothing else. */
BOOL Logon_SetShell(void);

/* As the shell: folders open in File Manager from now on, if it is there, and "pmshell" can be typed. */
void Logon_TakeNames(void);

/* As the shell only: has folders open in File Manager, or in Explorer if that is chosen on F3. */
void Logon_TakeFolders(void);

/* The command line that starts this PMShell, as the shell or not. */
BOOL Logon_GetCommand(BOOL fShell, WCHAR *pszOut, UINT cchOut);

/* FALSE if it could not be done; then everything is as it was. */
BOOL Logon_SetChoice(LOGONCHOICE choice);
