/*
 * SHELL.C
 *   PMShell as the shell of Windows, in place of Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shell.h"
#include "actions.h"
#include "appwatch.h"
#include "clock.h"
#include "hotkeys.h"
#include "logon.h"
#include "shortcutkeys.h"
#include "startup.h"
#include "sysint.h"
#include "tray.h"
#include "util.h"

static const WCHAR c_szExplorer[] = L"explorer.exe";

static BOOL s_fRestart;

/* "start" of Windows XP puts two spaces before it. */
BOOL Shell_IsAskedBy(const WCHAR *pszCommandLine)
{
    WCHAR szArgs[MAX_PATH];

    Str_Copy(szArgs, ARRAYSIZE(szArgs), PathGetArgsW(pszCommandLine));
    StrTrimW(szArgs, L" \t");
    return lstrcmpiW(szArgs, LOGON_SHELLSWITCH) == 0;
}

BOOL Shell_WasAsked(void)
{
    if (Shell_IsAskedBy(GetCommandLineW()))
        return TRUE;

    /* Started by hand, say from Task Manager, in a session whose shell has ended. */
    return g_sysint.IsShell() && Logon_GetChoice() == LOGON_SHELL;
}

void Shell_Arriving(void)
{
    g_sysint.SetShell(NULL);
    g_sysint.SetFolderOpener(NULL);
}

/* The host of the apps has the shell window, and Explorer is the shell only when nobody has it. */
static BOOL StartExplorer(void)
{
    g_sysint.EndAppHost(TRUE);
    return g_sysint.StartCommand(c_szExplorer);
}

void Shell_GiveUp(void)
{
    StartExplorer();
}

void Shell_Arrived(void)
{
    BOOL fFirstTime = g_sysint.IsFirstTimeInSession();

    /* Windows takes no notice of a shell that has not asked for this: some of what it would tell never comes. */
    g_sysint.HideMinimized();

    /* Before anything can start Explorer. */
    g_sysint.TakeShellPlace(TRUE);

    /* Explorer asks for it before it says that it is there. */
    if (fFirstTime)
        g_sysint.PlayStartSound();

    /* Windows 8 and later show the desktop when the shell says it is there. */
    g_sysint.ShellIsReady();
    HotKeys_Take(TRUE);
    g_sysint.HearMediaKeys(TRUE);
    ShortcutKeys_Take(TRUE);

    /* Before the startup programs, which bring their icons. */
    Clock_Show(TRUE);
    Actions_ShowTray(Tray_Start());

    /* Started again from another program, it would stay behind that one. */
    SetForegroundWindow(g_hwndFrame);

    /*
     * A shell that is started again in the same session must not start them
     * twice. The mark comes first, for whoever else would start them.
     */
    if (fFirstTime)
    {
        g_sysint.ClaimStartup();
        Startup_RunAll();
    }

    AppWatch_Start();

    if (!Logon_SetShell())
        Msg_Show(g_hwndFrame, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
    else
        Logon_TakeNames();
}

void Shell_WantRestart(void)
{
    s_fRestart = TRUE;
}

BOOL Shell_RestartIfWanted(void)
{
    WCHAR szCommand[MAX_PATH + 16];
    BOOL fShell = g_sysint.IsShell();

    if (!s_fRestart)
        return FALSE;

    s_fRestart = FALSE;
    g_sysint.TakeShellPlace(FALSE);     /* for the next one */
    if ((!Logon_GetCommand(fShell, szCommand, ARRAYSIZE(szCommand)) || !g_sysint.StartCommand(szCommand)) && fShell)
        Shell_GiveUp();
    return TRUE;
}
