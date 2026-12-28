/*
 * PLACE.H
 *   The folder PMShell is in. For all accounts it has to be one that they
 *   can open, and not, say, in somebody's downloads.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The folder of this PMShell. */
void Place_Get(WCHAR *pszFolder, UINT cchFolder);

/* FALSE for a folder within the user's own, or on a drive that may not be there. */
BOOL Place_IsForAll(const WCHAR *pszFolder);

/* The one that is offered: PMShell on the drive of Windows. */
void Place_GetOffer(WCHAR *pszFolder, UINT cchFolder);

/*
 * Copies the files of this PMShell there, and makes the folder, in which
 * only administrators may write: what starts for everybody is not to be
 * replaced by anybody. Nothing to do if it is the folder PMShell is in.
 * Returns 0, or the string that says what went wrong.
 */
UINT Place_CopyTo(const WCHAR *pszFolder);

/* The tests have a folder of their own for it. */
void Place_SetFolder(const WCHAR *pszFolder);
