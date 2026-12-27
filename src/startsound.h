/*
 * STARTSOUND.H
 *   The sound of Windows starting, from Windows Vista on.
 *
 *   The sign-in screen plays it, once after the computer has started. But
 *   when Windows signs in by itself, that screen leaves it to the shell:
 *   Explorer then asks a part of Windows (in authui.dll) to play it "if
 *   necessary". That part knows whether it was played already, and looks
 *   itself at the check box "Play Windows Startup sound" in the Sound
 *   control panel. So PMShell asks the same, and has no setting of its own.
 *
 *   Up to Windows 7 the shell also plays the sound of signing in ("Windows
 *   Logon" in the list of sounds), whenever it was not the other one's turn.
 *
 *   On Windows XP nothing is to be done: winlogon.exe plays the sound there,
 *   whatever the shell is.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Reached through g_sysint only, once in a session. */
void StartSound_PlayIfNecessary(void);
