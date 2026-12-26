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

/*
 * The ways to leave Windows. A dialog ends with one of these, so none of
 * them is 0, which is what a dialog that could not be shown returns.
 */
enum {
    EXITWIN_NOTHING = 1,
    EXITWIN_SHUTDOWN,
    EXITWIN_RESTART,
    EXITWIN_SIGNOUT,
    EXITWIN_LOCK,
    EXITWIN_SLEEP,
    EXITWIN_HIBERNATE
};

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

    /* TRUE if PMShell stands in for Explorer in this session, now. */
    BOOL (*IsShell)(void);

    /* TRUE if this computer can leave Windows in this way: one of EXITWIN_*. */
    BOOL (*CanLeaveWindows)(int nHow);

    /*
     * Leaves Windows, at once. Programs may still ask the user to save.
     * No test may ever reach the real one.
     */
    BOOL (*LeaveWindows)(int nHow);

    /* The registry's part in signing in; logonreg.h says what each does. */
    BOOL (*GetShell)(WCHAR *pszOut, UINT cchOut);
    BOOL (*SetShell)(const WCHAR *pszCommand);
    BOOL (*GetRunCommand)(UINT iCommand, WCHAR *pszOut, UINT cchOut);
    BOOL (*IsStartupItemOn)(BOOL fCommon, const WCHAR *pszFileName);

    /* Starts a command line as it stands, without a word if it fails. */
    BOOL (*StartCommand)(const WCHAR *pszCommand);

    /* Tells Windows that the shell is up. */
    void (*ShellIsReady)(void);

    /* TRUE the first time it is asked after a sign-in, whichever PMShell asks. */
    BOOL (*IsFirstTimeInSession)(void);
} SYSINT;

/* The table in use. It starts out as the real thing. */
extern SYSINT g_sysint;
