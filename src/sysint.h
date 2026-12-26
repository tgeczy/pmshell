/*
 * SYSINT.H
 *   Where PMShell reaches outside itself: message boxes, starting a
 *   program, file operations done by the shell, and the dialogs it
 *   borrows from the system. Every such call goes through one table of
 *   functions, so that the tests can put their own in its place and
 *   press Enter on an item without starting it, or delete one without a
 *   box that waits for an answer nobody gives.
 *
 * Copyright (c) 2024 Vortesys, Brady McDermott
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The file operations PMShell asks of the shell. */
enum { FILEOP_MOVE, FILEOP_COPY, FILEOP_DELETE };

typedef struct SYSINT {
    /* A message box; returns the button, IDOK and so on. */
    int  (*ShowMessage)(HWND hwndOwner, const WCHAR *pszText, const WCHAR *pszTitle, UINT uFlags);

    /* Starts a shortcut or program. On failure the shell has told the user why. */
    BOOL (*Launch)(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator);

    /*
     * Moves or copies one file into a folder, or deletes it to the
     * Recycle Bin. pszToFolder is not used for a delete.
     */
    BOOL (*FileOperation)(HWND hwndOwner, int nOperation, const WCHAR *pszFile, const WCHAR *pszToFolder);

    /* The shell's property sheet of a file. */
    void (*ShowProperties)(HWND hwndOwner, const WCHAR *pszPath);

    /* The system's own Run dialog. */
    void (*ShowRunDialog)(HWND hwndOwner);

    /* The system's About box, with PMShell's name on it. */
    void (*ShowAbout)(HWND hwndOwner);
} SYSINT;

/* The table in use. It starts out as the real thing. */
extern SYSINT g_sysint;
