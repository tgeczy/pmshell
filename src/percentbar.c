/*
 * PERCENTBAR.C
 *   Draws the number on a progress bar.
 *
 *   Each half is one call that fills it and writes the whole number on it,
 *   cut off where the half ends. So nothing flickers, and no picture has to
 *   be kept. The colours come in the pairs that Windows promises to be
 *   readable, also under high contrast.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "percentbar.h"
#include <commctrl.h>
#include <shlwapi.h>

typedef HRESULT (WINAPI *SETTHEMEPROC)(HWND hwnd, LPCWSTR pszName, LPCWSTR pszIds);

/* The window procedure of Windows is the same for all of them. What is kept with each: whether there is a number. */
static WNDPROC s_pfnBar;

static void DrawPart(HDC hdc, const RECT *prc, int x, int y, const WCHAR *psz, int nBack, int nText)
{
    SetBkColor(hdc, GetSysColor(nBack));
    SetTextColor(hdc, GetSysColor(nText));
    ExtTextOutW(hdc, x, y, ETO_OPAQUE | ETO_CLIPPED, prc, psz, (UINT)lstrlenW(psz), NULL);
}

static void Draw(HWND hwnd, HDC hdc)
{
    HFONT hfont = (HFONT)SendMessageW(GetParent(hwnd), WM_GETFONT, 0, 0);
    int nPercent = (int)SendMessageW(hwnd, PBM_GETPOS, 0, 0);
    int nSaved = SaveDC(hdc);
    WCHAR sz[16] = L"";
    SIZE size = { 0, 0 };
    RECT rc, rcPart;
    int x, y;

    /* Any program can set the position, and the range. */
    nPercent = max(0, min(nPercent, 100));
    if (GetWindowLongPtrW(hwnd, GWLP_USERDATA) != 0)
        wnsprintfW(sz, ARRAYSIZE(sz), L"%d%%", nPercent);

    GetClientRect(hwnd, &rc);
    FrameRect(hdc, &rc, GetSysColorBrush(COLOR_WINDOWTEXT));
    InflateRect(&rc, -1, -1);

    if (hfont != NULL)
        SelectObject(hdc, hfont);
    SetTextAlign(hdc, TA_LEFT | TA_TOP);
    GetTextExtentPoint32W(hdc, sz, lstrlenW(sz), &size);
    x = (rc.left + rc.right - size.cx) / 2;
    y = (rc.top + rc.bottom - size.cy) / 2;

    rcPart = rc;
    rcPart.right = rc.left + MulDiv(rc.right - rc.left, nPercent, 100);
    DrawPart(hdc, &rcPart, x, y, sz, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT);
    rcPart.left = rcPart.right;
    rcPart.right = rc.right;
    DrawPart(hdc, &rcPart, x, y, sz, COLOR_WINDOW, COLOR_WINDOWTEXT);
    RestoreDC(hdc, nSaved);
}

static LRESULT CALLBACK BarProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;

    switch (uMsg)
    {
    case WM_PAINT:
        if (BeginPaint(hwnd, &ps) != NULL)
            Draw(hwnd, ps.hdc);
        EndPaint(hwnd, &ps);
        return 0;

    case WM_PRINTCLIENT:
        Draw(hwnd, (HDC)wParam);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_SYSCOLORCHANGE:
    case WM_SIZE:
        InvalidateRect(hwnd, NULL, FALSE);
        break;
    }
    return CallWindowProcW(s_pfnBar, hwnd, uMsg, wParam, lParam);
}

void PercentBar_Begin(HWND hwndBar)
{
    HMODULE hmod = GetModuleHandleW(L"uxtheme.dll");
    SETTHEMEPROC pfn = hmod != NULL ? (SETTHEMEPROC)(void *)GetProcAddress(hmod, "SetWindowTheme") : NULL;
    WNDPROC pfnBar = (WNDPROC)GetWindowLongPtrW(hwndBar, GWLP_WNDPROC);

    if (hwndBar == NULL || pfnBar == BarProc)
        return;

    /* With a theme a light runs over the bar again and again, and it gets to its position only after a while. */
    if (pfn != NULL)
        pfn(hwndBar, L"", L"");

    SendMessageW(hwndBar, PBM_SETRANGE32, 0, 100);
    SetWindowLongPtrW(hwndBar, GWLP_USERDATA, FALSE);
    s_pfnBar = pfnBar;
    SetWindowLongPtrW(hwndBar, GWLP_WNDPROC, (LONG_PTR)BarProc);

    /* The line around it is drawn here; that of Windows would be a second one. */
    SetWindowLongPtrW(hwndBar, GWL_EXSTYLE, GetWindowLongPtrW(hwndBar, GWL_EXSTYLE) & ~WS_EX_STATICEDGE);
    SetWindowPos(hwndBar, NULL, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void PercentBar_Set(HWND hwndBar, int nPercent)
{
    BOOL fKnown = nPercent != PERCENT_UNKNOWN;

    nPercent = max(0, min(nPercent, 100));
    if (GetWindowLongPtrW(hwndBar, GWLP_USERDATA) == fKnown &&
        SendMessageW(hwndBar, PBM_GETPOS, 0, 0) == nPercent)
        return;

    SetWindowLongPtrW(hwndBar, GWLP_USERDATA, fKnown);
    SendMessageW(hwndBar, PBM_SETPOS, (WPARAM)nPercent, 0);

    /* Windows thinks of the part that has grown, and not of the number. */
    InvalidateRect(hwndBar, NULL, FALSE);
}
