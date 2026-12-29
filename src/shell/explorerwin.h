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

/* To the frame: lParam is the full path of the selected file, freed with Mem_Free. */
#define WM_EXPLORERFILE (WM_APP + 14)

/* A window has come up in some program. */
void ExplorerWin_OnNewWindow(HWND hwnd);

/* WM_EXPLORERFILE. */
void ExplorerWin_OnFile(WCHAR *pszPath);

/*
 * The part that reaches out, through g_sysint: waits, on a thread, until
 * the window has a file selected, tells the frame and closes the window.
 * After a second or two without one it is left as it is.
 */
void ExplorerWin_Read(HWND hwnd);
