/*
 * CRASH.H
 *   Without a shell there is an empty screen and no keys that open anything,
 *   and Windows does not bring another program than Explorer back. So a
 *   PMShell that crashes in place of Explorer starts the next one itself;
 *   if that one crashes at once as well, Explorer comes instead.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { CRASH_NONE, CRASH_ONCE, CRASH_AGAIN };

/*
 * Why this PMShell was started: CRASH_ONCE after a crash, CRASH_AGAIN if
 * that was the second in a short time. Waits until the crashed one is
 * gone. Asked once, before anything else.
 */
int  Crash_LookBack(void);

/*
 * TRUE if PMShell was to be the shell of the next sign-in as well. Shell_Arriving
 * takes that back for the time of the start, so a crash then would forget it.
 */
BOOL Crash_WasChosen(void);
void Crash_SetChosen(BOOL fChosen);

/* From now on a crash starts PMShell again. */
void Crash_Watch(void);

/* Tells the user that it has been started again. */
void Crash_Tell(void);

/* What the next one is told, if this one crashes after so long. */
int  Crash_Judge(DWORD msUp);
