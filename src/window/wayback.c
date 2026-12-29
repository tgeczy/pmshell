/*
 * WAYBACK.C
 *   The window from which a key brought the user to PMShell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "wayback.h"
#include "sysint.h"

static HWND s_hwndCameFrom;

void WayBack_Note(void)
{
    if (!g_sysint.IsInFront())
        s_hwndCameFrom = g_sysint.GetFront();
}

void WayBack_Forget(void)
{
    s_hwndCameFrom = NULL;
}

BOOL WayBack_Go(void)
{
    HWND hwnd = s_hwndCameFrom;

    s_hwndCameFrom = NULL;
    if (hwnd == NULL || !IsWindow(hwnd) || !IsWindowVisible(hwnd))
        return FALSE;

    g_sysint.SwitchTo(hwnd);
    return TRUE;
}
