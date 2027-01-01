/*
 * HOTKEYS.H
 *   The keys that work in every program when PMShell is the shell, and
 *   that Explorer would have answered. Windows itself still answers
 *   Windows+L, Windows+U and Ctrl+Shift+Esc, before Windows 11 24H2
 *   Alt+Tab, and in Windows 7 Windows+P. The keys that shortcuts have of
 *   their own are in shortcutkeys.h.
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
    HOTKEY_MINIMIZED,
    HOTKEY_PMSHELL,
    HOTKEY_SETTINGS,
    HOTKEY_WINX,
    HOTKEY_DESKTOP,
    HOTKEY_SCREENS,
    HOTKEY_TASKS,
    HOTKEY_TASKLIST,
    HOTKEY_FIND,
    HOTKEY_FINDFILE,
    HOTKEY_FINDANY,
    HOTKEY_SYSTEM,
    HOTKEY_LANGUAGE,
    HOTKEY_EMOJI,
    HOTKEY_EMOJITOO,        /* Windows has two keys for it */
    HOTKEY_CLIPBOARD,
    HOTKEY_DICTATION,
    HOTKEY_DESKNEW,         /* these are taken in desks.c */
    HOTKEY_DESKLEFT,
    HOTKEY_DESKRIGHT,
    HOTKEY_DESKCLOSE,
    HOTKEY_TRY,             /* only to see whether a key is free, and given back at once */
    HOTKEY_SWITCHCANCEL     /* taken by the switcher, only while its list is open */
};

/* Takes the keys, or gives them back. */
void HotKeys_Take(BOOL fTake);

/* Tries again for the key that what runs apps had when PMShell was restarted; it goes with that program. */
void HotKeys_Retry(void);

/* The setting for the Windows key may have changed. */
void HotKeys_UpdateWinKey(void);

/* What Alt+Tab shows has been chosen anew. */
void HotKeys_UpdateSwitcher(void);

/* Tells the user that another program has these keys. */
void HotKeys_TellHeld(const WCHAR *pszKeys);

/* TRUE if this press only comes from the key being held down, before Windows 7. Ask once for each press. */
BOOL HotKeys_IsRepeat(UINT vkKey);

/* Does what the key is for. */
void HotKeys_On(int idHotKey);
