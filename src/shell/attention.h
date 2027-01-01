/*
 * ATTENTION.H
 *   Windows that blink on Explorer's taskbar because they want the user:
 *   a message has come, a question waits. The list of open windows says it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* A message to the shell about a window; nCode is HSHELL_*. */
void Attention_OnShellHook(WPARAM nCode, HWND hwnd);

BOOL Attention_IsWantedBy(HWND hwnd);

/* The name of a window for a list, with the word right behind it that it wants attention. */
void Attention_GetName(HWND hwnd, WCHAR *pszOut, UINT cchOut);
