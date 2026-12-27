/*
 * MEDIAKEYS.H
 *   The volume keys and the keys for play, pause and skip, when PMShell is
 *   the shell. Windows hands them to the program in front, and if that has
 *   no use for them to the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* From now on Windows tells the frame of these keys, or no longer. */
BOOL MediaKeys_Hear(BOOL fHear);

/* Every message of the frame comes by here. TRUE if it was one of these keys, or other news for the shell. */
BOOL MediaKeys_OnMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
