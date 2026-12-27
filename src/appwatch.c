/*
 * APPWATCH.C
 *   Ends the host of the apps when no app is open any more.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appwatch.h"
#include "resource.h"
#include "sysint.h"
#include "tasks.h"

#define WATCH_MS        2000
#define IDLE_TICKS      3       /* an app may be about to show its window */

static UINT s_cIdle;

void AppWatch_Start(void)
{
    s_cIdle = 0;
    SetTimer(g_hwndFrame, IDT_APPWATCH, WATCH_MS, NULL);
}

void AppWatch_Stop(void)
{
    KillTimer(g_hwndFrame, IDT_APPWATCH);
}

BOOL AppWatch_OnTimer(UINT_PTR idTimer)
{
    if (idTimer != IDT_APPWATCH)
        return FALSE;

    if (!g_sysint.IsAppHostIdle() || Tasks_HasApp())
        s_cIdle = 0;
    else if (++s_cIdle >= IDLE_TICKS)
    {
        s_cIdle = 0;
        g_sysint.EndAppHost(FALSE);
    }

    return TRUE;
}
