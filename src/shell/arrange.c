/*
 * ARRANGE.C
 *   Cascades or tiles the windows of programs.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "arrange.h"
#include "util.h"

#define ANSWER_MS   200

static BOOL CanBeArranged(HWND hwnd)
{
    DWORD_PTR dwUnused;

    return IsWindowVisible(hwnd) && !IsIconic(hwnd) &&
        SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, ANSWER_MS, &dwUnused) != 0;
}

UINT Arrange_Windows(const HWND *ahwnd, UINT cWindows, int nHow)
{
    HWND *ahwndOpen = Mem_Alloc((cWindows + 1) * sizeof(*ahwndOpen));
    UINT c = 0;
    UINT i;

    /* The last one of a cascade lies on top: the one in front comes last. */
    for (i = cWindows; ahwndOpen != NULL && i-- > 0; )
    {
        if (!CanBeArranged(ahwnd[i]))
            continue;
        if (IsZoomed(ahwnd[i]))
            ShowWindow(ahwnd[i], SW_SHOWNOACTIVATE);
        ahwndOpen[c++] = ahwnd[i];
    }

    if (c > 0 && nHow == ARRANGE_CASCADE)
        CascadeWindows(NULL, 0, NULL, c, ahwndOpen);
    else if (c > 0)
        TileWindows(NULL, nHow == ARRANGE_TILE ? MDITILE_HORIZONTAL : MDITILE_VERTICAL, NULL, c, ahwndOpen);

    Mem_Free(ahwndOpen);
    return c;
}
