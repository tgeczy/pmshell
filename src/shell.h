/*
 * SHELL.H
 *   PMShell as the shell of Windows, in place of Explorer. Windows then
 *   starts it at sign-in as "pmshell.exe /shell".
 *
 *   The way back is made first. Shell_Arriving gives the next sign-in back
 *   to Explorer before anything else is done, and Shell_Arrived takes it
 *   again only when PMShell is up and the user has said to keep it. So a
 *   PMShell that fails to start is the shell once, and not again.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* TRUE if Windows started this PMShell as its shell. */
BOOL Shell_WasAsked(void);

/* First of all, before the program is brought up. */
void Shell_Arriving(void);

/* When the window is there: starts what starts with Windows, and asks about a first time. */
void Shell_Arrived(void);

/* When PMShell could not be brought up: Explorer takes over at once. */
void Shell_GiveUp(void);

/* The frame passes on the keys that work in every program; Windows+R is one. */
void Shell_OnHotKey(int idHotKey);
