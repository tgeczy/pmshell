/*
 * MAIN.C
 *   Where PMShell starts.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "app.h"
#include "crash.h"
#include "frame.h"
#include "handover.h"
#include "install.h"
#include "logon.h"
#include "shell.h"
#include "sysint.h"
#include "update.h"
#include "util.h"

/* Another PMShell in the place of this one, whose files are no longer there. */
static BOOL StartOther(BOOL fShell)
{
    WCHAR szCommand[MAX_PATH + 16];

    return Logon_GetCommand(fShell, szCommand, ARRAYSIZE(szCommand)) && g_sysint.StartCommand(szCommand);
}

/*
 * A new version that keeps crashing, just installed: the one before takes
 * its place again, and is started. FALSE if there is none.
 */
static BOOL GoBack(void)
{
    if (!Install_GoBack())
        return FALSE;

    g_hInst = GetModuleHandleW(NULL);
    Msg_Show(NULL, IDS_UPDATE_BACK, NULL, NULL, MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
    if (Crash_WasChosen())
        Logon_SetShell();
    if (StartOther(TRUE))
        return TRUE;

    g_sysint.SetShell(NULL);
    return FALSE;
}

static int Run(void)
{
    int nCrash = Crash_LookBack();
    BOOL fShell = Shell_WasAsked();
    BOOL fNew;
    MSG msg;

    /* One PMShell is enough: a second start brings the first forward. */
    if (Frame_ActivatePrevious())
        return 0;

    /* An update was cut off in the middle. */
    if (Install_Recover() && StartOther(fShell))
        return 1;

    fNew = Handover_LookBack();
    if (fShell)
    {
        /* Windows XP starts Explorer when the shell ends, but not when it ends with 1. */
        if (nCrash == CRASH_AGAIN && GoBack())
            return 1;

        Shell_Arriving();

        /* PMShell cannot keep itself up here, and an empty screen helps nobody. */
        if (nCrash == CRASH_AGAIN)
        {
            Shell_GiveUp();
            g_hInst = GetModuleHandleW(NULL);
            Msg_Show(NULL, IDS_CRASHEDAGAIN, NULL, NULL, MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
            return 0;
        }

        /* The version before waits, and is the one that does something. */
        if (!fNew)
            Crash_Watch();
    }

    if (!App_Init())
    {
        if (fShell && !fNew)
            Shell_GiveUp();
        return 1;
    }

    if (fShell)
    {
        Shell_Arrived();
        Handover_TellReady();
        if (fNew)
            Crash_Watch();
        Crash_Tell();
    }
    Handover_TellReady();
    Update_Start();

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        App_ProcessMessage(&msg);

    App_Shutdown();

    /* Windows XP starts Explorer when the shell ends, but not when it ends with 1. */
    return Shell_RestartIfWanted() ? 1 : (int)msg.wParam;
}

/*
 * The program has no C runtime under it, so the system calls this
 * directly and nothing runs before it.
 */
void WINAPI PMShellEntry(void)
{
    ExitProcess((UINT)Run());
}
