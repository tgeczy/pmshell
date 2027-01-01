/*
 * PATHVAR.H
 *   The folder of PMShell in PATH, so that "pmshell" can be typed anywhere.
 *   The name in the registry, see openreg.h, is not enough: Windows leaves
 *   it out for a program that runs as administrator, and a command prompt
 *   does not know it at all.
 *
 *   It is the PATH of this user. Programs the user runs as administrator
 *   have it too. The one of the whole computer is left alone: the services
 *   of Windows look for their files there, and PMShell's folder may be one
 *   that anybody can write to.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Puts the folder at the end of PATH, in place of the one that was put there before; NULL only takes that one out. */
BOOL PathVar_SetFolder(const WCHAR *pszFolder);

/*
 * The same for a text: pszOld goes, pszNew comes, and either may be NULL.
 * *pfAdded is FALSE if pszNew was there already. Free the result with
 * Mem_Free; NULL if there is no memory.
 */
WCHAR *PathVar_Change(const WCHAR *pszPath, const WCHAR *pszOld, const WCHAR *pszNew, BOOL *pfAdded);
