/*
 * SHELL.C
 *   PMShell as the shell of Windows, in place of Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shell.h"
#include "logon.h"
#include "settings.h"
#include "startup.h"
#include "sysint.h"
#include "util.h"

#define HOTKEY_RUN      1

static const WCHAR c_szExplorer[] = L"explorer.exe";

BOOL Shell_WasAsked(void)
{
    return lstrcmpiW(PathGetArgsW(GetCommandLineW()), LOGON_SHELLSWITCH) == 0;
}

void Shell_Arriving(void)
{
    g_sysint.SetShell(NULL);
}

void Shell_GiveUp(void)
{
    g_sysint.StartCommand(c_szExplorer);
}

/* The keys Explorer would have answered in every program. */
static void TakeHotKeys(BOOL fTake)
{
    if (fTake)
        RegisterHotKey(g_hwndFrame, HOTKEY_RUN, MOD_WIN, 'R');
    else
        UnregisterHotKey(g_hwndFrame, HOTKEY_RUN);
}

void Shell_OnHotKey(int idHotKey)
{
    /* No owner: the dialog of a minimized window would be hidden with it. */
    if (idHotKey == HOTKEY_RUN)
        g_sysint.ShowRunDialog(NULL);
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
    TakeHotKeys(TRUE);

    /* A shell that is started again in the same session must not start them twice. */
    if (g_sysint.IsFirstTimeInSession())
        Startup_RunAll();

    if (!g_settings.fShellKept && !AskToKeep())
    {
        TakeHotKeys(FALSE);
        g_sysint.StartCommand(c_szExplorer);
        return;
    }

    g_settings.fShellKept = TRUE;
    Settings_SaveOptions();

    if (!Logon_SetShell())
        Msg_Show(g_hwndFrame, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
}
