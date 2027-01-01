/*
 * VOLUMEBOX.C
 *   Shows how loud the computer is for a moment.
 *
 *   The word and the number are controls of their own. While the box is up
 *   only the number changes, so a screen reader says "Volume", "52%", and
 *   then "54%" and "56%" while the key is held.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "volumebox.h"
#include "a11y.h"
#include "util.h"

#define IDT_GONE        1
#define SHOWN_MS        2000

/* In quarters of the average width and eighths of the height of a letter, as in a dialog. */
#define BOX_CX          140
#define BOX_CY          36
#define MARGIN          7
#define TEXT_CY         10
#define BAR_CY          8
#define FROM_EDGE       24
#define GAP             4

static HWND  s_hwnd;
static HWND  s_hwndNumber;
static HFONT s_hfont;
static UINT  s_uShown;          /* the length of the bar */
static BOOL  s_fBar;            /* it has one: it shows the volume */

static HFONT MakeFont(void)
{
    NONCLIENTMETRICSW ncm;

    ZeroMemory(&ncm, sizeof(ncm));
    ncm.cbSize = CCSIZEOF_STRUCT(NONCLIENTMETRICSW, lfMessageFont);
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0))
        return NULL;
    return CreateFontIndirectW(&ncm.lfMessageFont);
}

/* The rectangle in the units above, made into pixels for the font. */
static RECT InPixels(int x, int y, int cx, int cy)
{
    HDC hdc = GetDC(NULL);
    HGDIOBJ hOld = SelectObject(hdc, s_hfont != NULL ? (HGDIOBJ)s_hfont : GetStockObject(DEFAULT_GUI_FONT));
    TEXTMETRICW tm;
    RECT rc;

    GetTextMetricsW(hdc, &tm);
    SelectObject(hdc, hOld);
    ReleaseDC(NULL, hdc);

    SetRect(&rc, MulDiv(x, tm.tmAveCharWidth, 4), MulDiv(y, tm.tmHeight, 8),
        MulDiv(x + cx, tm.tmAveCharWidth, 4), MulDiv(y + cy, tm.tmHeight, 8));
    return rc;
}

/* The room a text needs, in the units above, with a gap after it. */
static int GetWidth(const WCHAR *pszText)
{
    HDC hdc = GetDC(NULL);
    HGDIOBJ hOld = SelectObject(hdc, s_hfont != NULL ? (HGDIOBJ)s_hfont : GetStockObject(DEFAULT_GUI_FONT));
    TEXTMETRICW tm;
    SIZE size = { 0, 0 };

    GetTextMetricsW(hdc, &tm);
    GetTextExtentPoint32W(hdc, pszText, lstrlenW(pszText), &size);
    SelectObject(hdc, hOld);
    ReleaseDC(NULL, hdc);
    return MulDiv(size.cx, 4, tm.tmAveCharWidth) + GAP;
}

static void PaintBar(HDC hdc)
{
    RECT rc = InPixels(MARGIN, BOX_CY - MARGIN - BAR_CY, BOX_CX - 2 * MARGIN, BAR_CY);

    DrawEdge(hdc, &rc, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
    FillRect(hdc, &rc, GetSysColorBrush(COLOR_WINDOW));
    rc.right = rc.left + MulDiv(rc.right - rc.left, (int)s_uShown, 100);
    FillRect(hdc, &rc, GetSysColorBrush(COLOR_HIGHLIGHT));
}

static LRESULT CALLBACK BoxWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;

    switch (uMsg)
    {
    case WM_PAINT:
        BeginPaint(hwnd, &ps);
        if (s_fBar)
            PaintBar(ps.hdc);
        EndPaint(hwnd, &ps);
        return 0;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_LBUTTONUP:
    case WM_TIMER:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        s_hwnd = NULL;
        s_hwndNumber = NULL;
        if (s_hfont != NULL)
            DeleteObject(s_hfont);
        s_hfont = NULL;
        return 0;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static HWND AddText(const WCHAR *pszText, DWORD dwStyle, int x, int cx)
{
    RECT rc = InPixels(x, MARGIN, cx, TEXT_CY);
    HWND hwnd = CreateWindowExW(0, WC_STATICW, pszText, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | dwStyle,
        rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, s_hwnd, NULL, g_hInst, NULL);

    if (hwnd != NULL && s_hfont != NULL)
        SetWindowFont(hwnd, s_hfont, FALSE);
    return hwnd;
}

/* On the screen the user works on, in the middle above its lower edge. */
static BOOL Make(const WCHAR *pszTitle)
{
    static BOOL s_fRegistered;
    MONITORINFO mi;
    WNDCLASSW wc;
    HWND hwndFront = GetForegroundWindow();
    RECT rc;
    int cx, cy;

    if (!s_fRegistered)
    {
        ZeroMemory(&wc, sizeof(wc));
        wc.lpfnWndProc = BoxWndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = VOLUMEBOX_CLASS;
        s_fRegistered = RegisterClassW(&wc) != 0;
    }

    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(hwndFront, MONITOR_DEFAULTTOPRIMARY), &mi);

    s_hfont = MakeFont();
    rc = InPixels(0, 0, BOX_CX, BOX_CY);
    AdjustWindowRectEx(&rc, WS_POPUP | WS_DLGFRAME, FALSE, WS_EX_TOPMOST);
    cx = rc.right - rc.left;
    cy = rc.bottom - rc.top;

    s_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, VOLUMEBOX_CLASS, pszTitle,
        WS_POPUP | WS_DLGFRAME, (mi.rcWork.left + mi.rcWork.right - cx) / 2, mi.rcWork.bottom - cy - FROM_EDGE, cx, cy,
        NULL, NULL, g_hInst, NULL);
    if (s_hwnd == NULL && s_hfont != NULL)
    {
        DeleteObject(s_hfont);
        s_hfont = NULL;
    }
    return s_hwnd != NULL;
}

static void GetText(const VOLUME *pv, WCHAR *pszOut, UINT cchOut)
{
    if (pv == NULL)
        Str_Copy(pszOut, cchOut, Str_Load(IDS_VOLUME_NODEVICE));
    else
        wnsprintfW(pszOut, (int)cchOut, Str_Load(pv->fMuted ? IDS_VOLUME_MUTED : IDS_VOLUME_PERCENT), pv->uPercent);
}

/* What the box that is up is about. */
static BOOL IsAbout(const WCHAR *pszWhat)
{
    WCHAR szTitle[64] = L"";

    GetWindowTextW(s_hwnd, szTitle, ARRAYSIZE(szTitle));
    return lstrcmpW(szTitle, pszWhat) == 0;
}

/* One that is up for the same shows the new text; any other makes way. */
static void Show(const WCHAR *pszWhat, const WCHAR *pszHow, BOOL fBar)
{
    HWND hwndWord = NULL;
    int cxWord;

    if (s_hwnd != NULL && (s_fBar != fBar || !IsAbout(pszWhat)))
        DestroyWindow(s_hwnd);
    s_fBar = fBar;

    if (s_hwnd == NULL)
    {
        if (!Make(pszWhat))
            return;
        cxWord = min(GetWidth(pszWhat), BOX_CX / 2);
        hwndWord = AddText(pszWhat, SS_LEFT, MARGIN, cxWord);
        s_hwndNumber = AddText(pszHow, SS_RIGHT, MARGIN + cxWord, BOX_CX - 2 * MARGIN - cxWord);
    }
    else
    {
        SetWindowTextW(s_hwndNumber, pszHow);
        InvalidateRect(s_hwnd, NULL, TRUE);
    }

    SetWindowPos(s_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(s_hwnd, IDT_GONE, SHOWN_MS, NULL);

    if (hwndWord != NULL)
        A11y_AnnounceStatus(hwndWord);
    A11y_AnnounceStatus(s_hwndNumber);
}

void VolumeBox_Show(const VOLUME *pv)
{
    WCHAR szText[64];

    GetText(pv, szText, ARRAYSIZE(szText));
    s_uShown = pv != NULL && !pv->fMuted ? pv->uPercent : 0;
    Show(Str_Load(IDS_VOLUME), szText, TRUE);
}

void VolumeBox_ShowWords(const WCHAR *pszWhat, const WCHAR *pszHow)
{
    Show(pszWhat, pszHow, FALSE);
}
