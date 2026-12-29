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
#include "crash.h"
#include "desks.h"
#include "handover.h"
#include "hotkeys.h"
#include "itemops.h"
#include "install.h"
#include "logon.h"
#include "shortcutkeys.h"
#include "startup.h"
#include "sysint.h"
#include "tray.h"
#include "update.h"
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

static BOOL s_fWasChosen = TRUE;    /* PMShell was to be the shell at the next sign-in as well */

void Shell_Arriving(void)
{
    s_fWasChosen = Logon_GetChoice() == LOGON_SHELL || Crash_WasChosen() || Handover_WasChosen();
    Crash_SetChosen(s_fWasChosen);

    g_sysint.SetShell(NULL);
    g_sysint.SetFolderOpener(NULL);
    g_sysint.SetArchives(FALSE);
}

/* The host of the apps has the shell window, and Explorer is the shell only when nobody has it. */
static BOOL StartExplorer(void)
{
    /* Nobody else knows how to get them back. */
    Desks_ShowAll();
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

    /* The PMShell before may have ended in a crash. */
    Desks_ShowAll();

    /* Before anything can start Explorer. */
    g_sysint.TakeShellPlace(TRUE);
    g_sysint.KeepFolderList(TRUE, Items_ShowInFolder);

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

    /* Before the startup programs: an app that one of them opens is a new one. */
    AppWatch_Start();

    /*
     * A shell that is started again in the same session must not start them
     * twice. The mark comes first, for whoever else would start them.
     */
    if (fFirstTime)
    {
        g_sysint.ClaimStartup();
        Startup_RunAll();
    }

    /* Started again in the same session: Explorer may have been chosen on F3 since the sign-in. */
    if (!fFirstTime && !s_fWasChosen)
        return;

    if (!Logon_SetShell())
        Msg_Show(g_hwndFrame, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
    else
    {
        Crash_SetChosen(TRUE);
        Logon_TakeNames();
    }
}

void Shell_WantRestart(void)
{
    s_fRestart = TRUE;
}

/*
 * The new version, in the place of this one. Until it is up the next
 * sign-in belongs to Explorer. If it does not come up, the version before
 * takes its place again.
 */
static BOOL StartNewVersion(const WCHAR *pszCommand, BOOL fShell)
{
    BOOL fChosen = Logon_GetChoice() == LOGON_SHELL;
    BOOL fStarted;

    if (fChosen)
        g_sysint.SetShell(NULL);

    if (g_sysint.StartNewVersion(pszCommand, fChosen))
    {
        /* As the shell it does that itself. */
        if (fChosen && !fShell)
            Logon_SetShell();
        return TRUE;
    }

    if (!Update_GoBack())
        return FALSE;
    if (fChosen)
        Logon_SetShell();
    fStarted = g_sysint.StartCommand(pszCommand);
    if (!fStarted && fChosen)
        g_sysint.SetShell(NULL);

    /* It has taken its time, and the user would not know why the version is still the old one. */
    if (fStarted)
        Msg_Show(NULL, IDS_UPDATE_NOTSTARTED, NULL, NULL, MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
    return fStarted;
}

BOOL Shell_RestartIfWanted(void)
{
    WCHAR szCommand[MAX_PATH + 16];
    BOOL fShell = g_sysint.IsShell();
    BOOL fStarted;

    if (!s_fRestart)
        return FALSE;

    s_fRestart = FALSE;
    Desks_ShowAll();
    g_sysint.TakeShellPlace(FALSE);     /* for the next one */
    g_sysint.KeepFolderList(FALSE, NULL);
    fStarted = Logon_GetCommand(fShell, szCommand, ARRAYSIZE(szCommand)) &&
        (Install_IsDone() ? StartNewVersion(szCommand, fShell) : g_sysint.StartCommand(szCommand));
    if (!fStarted && fShell)
        Shell_GiveUp();
    return TRUE;
}
