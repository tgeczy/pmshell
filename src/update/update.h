/*
 * UPDATE.H
 *   Looks for a newer PMShell, by itself every so many hours or when
 *   asked, and installs it when the user says so and never else. What it
 *   finds by itself is told in a balloon; that it could not look is told
 *   only to who asked.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* When PMShell is up: looks from now on, and tells of the update that has just been made. */
void Update_Start(void);
BOOL Update_OnTimer(UINT_PTR idTimer);

/*
 * Looks now, and tells what there is in any case. TRUE if the user has
 * had it installed: PMShell is to be started again, see Frame_Restart.
 * pfnMay, or NULL, is asked last of all, before any file is touched; it
 * tells the user itself why not.
 */
BOOL Update_Ask(HWND hwndOwner, BOOL (*pfnMay)(HWND hwndOwner));

/*
 * The newest version in the place of this one, without a word and without
 * PMShell starting again: in a program of its own that has the rights for
 * it, see adminjob.h, which also says what is returned.
 */
DWORD Update_InstallNow(void);

/* A version that has just been installed is no good: the one before comes back. FALSE if there is none. */
BOOL Update_GoBack(void);
