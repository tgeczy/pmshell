/*
 * SHORTCUTKEYS.H
 *   The keys that shortcuts have of their own, such as Ctrl+Alt+N for
 *   NVDA. Explorer listens for those of the Start Menu and the Desktop;
 *   when PMShell is the shell, it does.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* For the frame, from the thread that reads the files. */
#define WM_SHORTCUTKEYS     (WM_APP + 6)

/* What WM_HOTKEY says for them: from here on, each has its own. */
#define HOTKEY_SHORTCUTS    0x100
#define SHORTCUTKEYS_MAX    256

/* Starts to listen, or stops. */
void ShortcutKeys_Take(BOOL fTake);

/* The groups have changed: their files are read again, on a thread, for there may be hundreds. */
void ShortcutKeys_Update(void);

/* WM_SHORTCUTKEYS has come, with this list; NULL if it was from somebody else. */
void ShortcutKeys_OnRead(void *pvList);

/* Starts the shortcut the key is of. */
void ShortcutKeys_On(int idHotKey);
