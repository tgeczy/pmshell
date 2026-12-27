/*
 * HOTKEYS.H
 *   The keys that work in every program when PMShell is the shell, and
 *   that Explorer would have answered. Windows itself still answers
 *   Windows+L and Ctrl+Shift+Esc, and before Windows 11 24H2 Alt+Tab.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Newer than the Windows XP the headers may be set to; see where it is used. */
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT    0x4000
#endif

/* What WM_HOTKEY says was pressed. */
enum {
    HOTKEY_RUN = 1,
    HOTKEY_FILEMANAGER,
    HOTKEY_SWITCH,
    HOTKEY_SWITCHBACK,
    HOTKEY_SWITCHSTAY,
    HOTKEY_TRAYICONS,
    HOTKEY_TRAYNOTES,
    HOTKEY_PMSHELL,
    HOTKEY_SETTINGS,
    HOTKEY_WINX,
    HOTKEY_DESKTOP,
    HOTKEY_SCREENS,
    HOTKEY_SWITCHCANCEL     /* taken by the switcher, only while its list is open */
};

/* Takes the keys, or gives them back. */
void HotKeys_Take(BOOL fTake);

/* Tries again for the key that what runs apps had when PMShell was restarted; it goes with that program. */
void HotKeys_Retry(void);

/* The setting for the Windows key may have changed. */
void HotKeys_UpdateWinKey(void);

/* Does what the key is for. */
void HotKeys_On(int idHotKey);
