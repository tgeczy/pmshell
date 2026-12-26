/*
 * MAIN.C
 *   Where PMShell starts.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "app.h"
#include "frame.h"

static int Run(void)
{
    MSG msg;

    /* One PMShell is enough: a second start brings the first forward. */
    if (Frame_ActivatePrevious())
        return 0;

    if (!App_Init())
        return 1;

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        App_ProcessMessage(&msg);

    App_Shutdown();
    return (int)msg.wParam;
}

/*
 * The program has no C runtime under it, so the system calls this
 * directly and nothing runs before it.
 */
void WINAPI PMShellEntry(void)
{
    ExitProcess((UINT)Run());
}
