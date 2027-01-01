/*
 * OPENREG.H
 *   How Windows finds our two programs, for this user: which program
 *   opens a folder, and which one the name "pmshell" stands for in the
 *   Run dialog and in Task Manager. Reached through g_sysint only.
 *
 *   While PMShell is the shell, folders open in File Manager: c:\ typed in
 *   the Run dialog, or a folder that another program asks Windows to
 *   open. They have to be given back to Explorer whenever PMShell is not.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Has pszProgram open folders and drives; NULL gives them back to
 * Explorer. If the user has set a file manager of their own there, it is
 * left alone, and FALSE is returned.
 */
BOOL OpenReg_SetFolderOpener(const WCHAR *pszProgram);

/* Has an Explorer window show archives such as .zip, which Windows leaves to the shell; FALSE takes that back. */
void OpenReg_SetArchives(BOOL fOpen);

/* Makes "pmshell" start this program file, by its name and by PATH, see pathvar.h; NULL forgets it. */
BOOL OpenReg_SetRunName(const WCHAR *pszProgram);

/* Whether the user has a place such as This PC shown on the desktop, {...}; fIfUnsaid if they never chose. */
BOOL OpenReg_IsPlaceShown(const WCHAR *pszId, BOOL fIfUnsaid);

/* Whether Explorer opens its windows in a program of their own; see shellplace.h. Returns what it was. */
BOOL OpenReg_SetSeparateFolders(BOOL fSeparate);
