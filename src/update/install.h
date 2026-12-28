/*
 * INSTALL.H
 *   Puts a new PMShell in the place of this one, which goes on running:
 *   Windows lets the file of a running program be moved, only not written.
 *
 *   The new files are laid beside the old ones first, and checked. Then
 *   all change places, or none: a list on the disk says what is under
 *   way, so that the next PMShell can put things right if this one is cut
 *   off in the middle. pmshell.exe is the last to go, so there is one to
 *   do that. The old files are kept until the new PMShell has been up for
 *   a while: if it does not start, or crashes at once, they come back.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* These two return 0, or the string that says what went wrong; what it is about goes to pszAbout, MAX_PATH long. */
UINT Install_Lay(const BYTE *pbZip, DWORD cbZip, DWORD dwVersion, WCHAR *pszAbout);
UINT Install_Swap(WCHAR *pszAbout);

/* The new files are not wanted after all. */
void Install_TakeAway(void);

/* TRUE if only an administrator may write in the folder. */
BOOL Install_NeedsAdmin(void);

/* TRUE if this PMShell has just put another in its place, or had it done by one with the rights for it. */
void Install_SetDone(void);
BOOL Install_IsDone(void);

/* TRUE while the files from before an update are kept; brings them back; and lets them go. */
BOOL Install_HasPrevious(void);

/* At the start: puts the files back if they were left halfway. TRUE if it did, and PMShell is to be started again. */
BOOL Install_Recover(void);

BOOL Install_GoBack(void);
void Install_ForgetPrevious(void);

/* The tests work in a folder of their own. */
void Install_SetFolder(const WCHAR *pszFolder);
