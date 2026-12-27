/*
 * SHELL.H
 *   PMShell as the shell of Windows, in place of Explorer. Windows then
 *   starts it at sign-in as "pmshell.exe /shell".
 *
 *   The way back is made first. Shell_Arriving gives the next sign-in back
 *   to Explorer before anything else is done, and Shell_Arrived takes it
 *   again only when PMShell is up. So a PMShell that fails to start is the
 *   shell once, and not again.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * TRUE if this PMShell is to be the shell: Windows started it as that, or
 * the user started it again by hand after the shell had ended.
 */
BOOL Shell_WasAsked(void);

/* The same, by the command line alone. */
BOOL Shell_IsAskedBy(const WCHAR *pszCommandLine);

/* First of all, before the program is brought up. */
void Shell_Arriving(void);

/* When the window is there: starts what starts with Windows, and is the shell of the next sign-in too. */
void Shell_Arrived(void);

/* When PMShell could not be brought up: Explorer takes over at once. */
void Shell_GiveUp(void);

/* Help, Restart PMShell: asked for while it runs, and done as its last act. */
void Shell_WantRestart(void);
BOOL Shell_RestartIfWanted(void);
