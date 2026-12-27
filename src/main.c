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
#include "shell.h"
#include "util.h"

static int Run(void)
{
    int nCrash = Crash_LookBack();
    BOOL fShell = Shell_WasAsked();
    MSG msg;

    /* One PMShell is enough: a second start brings the first forward. */
    if (Frame_ActivatePrevious())
        return 0;

    if (fShell)
    {
        Shell_Arriving();

        /* PMShell cannot keep itself up here, and an empty screen helps nobody. */
        if (nCrash == CRASH_AGAIN)
        {
            Shell_GiveUp();
            g_hInst = GetModuleHandleW(NULL);
            Msg_Show(NULL, IDS_CRASHEDAGAIN, NULL, NULL, MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
            return 0;
        }
        Crash_Watch();
    }

    if (!App_Init())
    {
        if (fShell)
            Shell_GiveUp();
        return 1;
    }

    if (fShell)
    {
        Shell_Arrived();
        Crash_Tell();
    }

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
