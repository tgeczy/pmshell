/*
 * HANDOVER.H
 *   The step from this PMShell to the new version it has just put in its
 *   place. The new one says when it is up. Until then only the old one,
 *   which waits without a window, sees to it that there is a shell: the
 *   new one starts nothing else, whatever happens to it.
 *
 *   How they talk can never change: the two are of different versions.
 *   Every later PMShell must read PMSHELL_HANDOVER and set the event
 *   PMShellReady-N, or at least show its frame, PMShellFrame, within two
 *   minutes, and must start no other PMShell or Explorer before that.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Starts the new one and waits. fChosen: PMShell is to be the shell at the
 * next sign-in too. FALSE if it did not come up; then it is not there any more.
 */
BOOL Handover_Start(const WCHAR *pszCommand, BOOL fChosen);

/* TRUE until the next one is called: this PMShell has been started by an old one. */
BOOL Handover_IsAwaited(void);

/* In the new one, before anything else: TRUE if an old one waits. */
BOOL Handover_LookBack(void);
BOOL Handover_WasChosen(void);

/* It is up. The old one may go. */
void Handover_TellReady(void);
