/*
 * SHELLPLACE.H
 *   The shell's place, on Windows XP.
 *
 *   An explorer.exe that is started there, be it for a folder or for the
 *   Control Panel, looks whether the shell window exists. If not, it
 *   becomes the shell, with its taskbar and the startup programs once
 *   more. So PMShell gives Windows a shell window that nobody sees.
 *
 *   Explorer then leaves its windows to the shell that is there, unless it
 *   is set to open them itself ("Launch folder windows in a separate
 *   process"). That is on as long as PMShell holds the place.
 *
 *   Windows also asks the shell to open folders; see foldertalk.h.
 *
 *   Later versions of Windows do not need it, and what runs the apps in
 *   Windows 11 wants the place for itself; see apphost.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Reached through g_sysint only. Takes the place, or gives it back. */
void ShellPlace_Take(BOOL fTake);
