/*
 * EXPLORERWIN.H
 *   A program that starts "explorer.exe /select,FILE" gets a window of
 *   Explorer's, whatever opens the folders: Windows asks nobody. While
 *   PMShell is the shell and folders open in File Manager, that window is
 *   replaced by one of File Manager's with the same file selected.
 *
 *   Only a window that comes up with a file selected is meant. Explorer
 *   opened by the user has none, and is left alone.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Sent to the frame: lParam is the full path of the selected file. TRUE if File Manager was started for it. */
#define WM_EXPLORERFILE (WM_APP + 14)

/* A window has come up in some program. */
void ExplorerWin_OnNewWindow(HWND hwnd);

/* From the thread that reads Explorer's window: shows this file in File Manager. */
BOOL ExplorerWin_GiveFile(const WCHAR *pszPath);

/* WM_EXPLORERFILE. */
BOOL ExplorerWin_OnFile(void);

/*
 * The part that reaches out, through g_sysint: waits, on a thread, until
 * the window has a file selected, tells the frame and closes the window.
 * After two seconds without one it is left as it is, and as soon as the
 * user presses a key or a button: what is selected then may be theirs.
 */
void ExplorerWin_Read(HWND hwnd);
