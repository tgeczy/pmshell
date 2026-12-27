/*
 * CLOCK.C
 *   The time of day at the right end of the bar.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "clock.h"
#include "status.h"

#define IDT_CLOCK       40
#define MINUTE_MS       60000
#define LATE_MS         50      /* so that the new minute has begun for certain */
#define MARGIN          16

static HWND s_hwnd;
static BOOL s_fShown;

BOOL Clock_Create(HWND hwndFrame, HFONT hFont)
{
    s_hwnd = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD | SS_RIGHT | SS_CENTERIMAGE | SS_NOPREFIX,
        0, 0, 0, 0, hwndFrame, NULL, g_hInst, NULL);
    if (s_hwnd == NULL)
        return FALSE;

    SendMessageW(s_hwnd, WM_SETFONT, (WPARAM)hFont, FALSE);
    return TRUE;
}

int Clock_Layout(int xRight, int y, int cy)
{
    HDC hdc;
    HGDIOBJ hOld;
    SIZE size;
    int cx;

    if (!s_fShown)
        return 0;

    /* Wide enough for any time of the day, in any way of writing it that is common. */
    hdc = GetDC(s_hwnd);
    hOld = SelectObject(hdc, (HGDIOBJ)SendMessageW(s_hwnd, WM_GETFONT, 0, 0));
    size.cx = 0;
    GetTextExtentPoint32W(hdc, L"00:00 MM", 8, &size);
    SelectObject(hdc, hOld);
    ReleaseDC(s_hwnd, hdc);

    cx = size.cx + MARGIN;
    MoveWindow(s_hwnd, xRight - cx, y, cx, cy, TRUE);
    return cx;
}

void Clock_Update(void)
{
    WCHAR szTime[64];
    WCHAR szBefore[64];
    SYSTEMTIME st;

    if (!s_fShown)
        return;

    Status_GetTime(szTime, ARRAYSIZE(szTime));
    GetWindowTextW(s_hwnd, szBefore, ARRAYSIZE(szBefore));
    if (lstrcmpW(szTime, szBefore) != 0)
        SetWindowTextW(s_hwnd, szTime);

    GetLocalTime(&st);
    SetTimer(g_hwndFrame, IDT_CLOCK, (UINT)(MINUTE_MS - st.wSecond * 1000 - st.wMilliseconds + LATE_MS), NULL);
}

void Clock_Show(BOOL fShow)
{
    s_fShown = fShow;
    ShowWindow(s_hwnd, fShow ? SW_SHOWNA : SW_HIDE);
    if (fShow)
        Clock_Update();
    else
        KillTimer(g_hwndFrame, IDT_CLOCK);
}

BOOL Clock_OnTimer(UINT_PTR idTimer)
{
    if (idTimer != IDT_CLOCK)
        return FALSE;

    Clock_Update();
    return TRUE;
}
