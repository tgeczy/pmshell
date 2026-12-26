/*
 * APPHOST.H
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 *   They cannot run by themselves: something has to give them their
 *   windows, and that is Explorer. From Windows 11 24H2 on Microsoft has
 *   a smaller program that does it too, ShellAppRuntime.exe. It takes the
 *   shell window for itself, so whoever asks who is the shell has to
 *   know it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* TRUE if a program with this file name is the host. */
BOOL AppHost_IsProgram(const WCHAR *pszFileName);

/* TRUE if the window is the host's. */
BOOL AppHost_Owns(HWND hwnd);
