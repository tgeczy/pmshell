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
#include "hotkeys.h"
#include "logon.h"
#include "settings.h"
#include "startup.h"
#include "sysint.h"
#include "tray.h"
#include "util.h"

static const WCHAR c_szExplorer[] = L"explorer.exe";

static BOOL s_fRestart;

BOOL Shell_WasAsked(void)
{
    if (lstrcmpiW(PathGetArgsW(GetCommandLineW()), LOGON_SHELLSWITCH) == 0)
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

/* After the first sign-in as the shell. No answer but Yes keeps it. */
static BOOL AskToKeep(void)
{
    return Msg_Show(g_hwndFrame, IDS_SHELLKEEP, NULL, NULL,
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND) == IDYES;
}

void Shell_Arrived(void)
{
    /* Windows 8 and later show the desktop when the shell says it is there. */
    g_sysint.ShellIsReady();
    HotKeys_Take(TRUE);

    /* Before the startup programs, which bring their icons. */
    Actions_ShowTray(Tray_Start());

    /* Started again from another program, it would stay behind that one. */
    SetForegroundWindow(g_hwndFrame);

    /*
     * A shell that is started again in the same session must not start them
     * twice. The mark comes first, for whoever else would start them.
     */
    if (g_sysint.IsFirstTimeInSession())
    {
        g_sysint.ClaimStartup();
        Startup_RunAll();
    }

    AppWatch_Start();

    if (!g_settings.fShellKept && !AskToKeep())
    {
        /* Explorer wants the keys and the icons for itself. */
        HotKeys_Take(FALSE);
        Tray_Stop();
        Actions_ShowTray(FALSE);
        g_sysint.SetRunName(NULL);

        /* Done already, unless it was refused then. */
        if (!g_sysint.SetShell(NULL))
            Msg_Show(g_hwndFrame, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);

        AppWatch_Stop();
        if (!StartExplorer())
        {
            Msg_Show(g_hwndFrame, IDS_EXPLORERFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
            HotKeys_Take(TRUE);
            AppWatch_Start();
            Actions_ShowTray(Tray_Start());
        }
        return;
    }

    g_settings.fShellKept = TRUE;
    if (!Settings_SaveOptions())
        Settings_TellNotSaved(g_hwndFrame);

    if (!Logon_SetShell())
        Msg_Show(g_hwndFrame, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
    else
        Logon_TakeNames();
}

void Shell_WantRestart(void)
{
    s_fRestart = TRUE;
}

void Shell_RestartIfWanted(void)
{
    WCHAR szCommand[MAX_PATH + 16];
    BOOL fShell = g_sysint.IsShell();

    if (!s_fRestart)
        return;

    s_fRestart = FALSE;
    if ((!Logon_GetCommand(fShell, szCommand, ARRAYSIZE(szCommand)) || !g_sysint.StartCommand(szCommand)) && fShell)
        Shell_GiveUp();
}
