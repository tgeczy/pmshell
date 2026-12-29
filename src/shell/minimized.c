/*
 * MINIMIZED.C
 *   The minimized windows along the bottom of the screen.
 *
 *   All of them are in one window behind all others, which is only as
 *   large as they need and transparent between them. It never becomes the
 *   active one, so neither a click nor a screen reader ends up there.
 *
 *   They fill two rows at most. If there are more, the last icon says how
 *   many, and opens the Task List, which has them all.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "minimized.h"
#include "desks.h"
#include "resource.h"
#include "switcher.h"
#include "tasks.h"
#include "util.h"

#define ITEMS_MAX       256
#define ROWS_MAX        2
#define TASKS_MAX       256
#define NAME_LINES      2
#define GAP             3
#define LOOK_MS         250         /* a window takes a moment to hide or to show itself */
#define ICON_MS         100
#define IDT_LOOK        1

typedef struct ITEM {
    HWND  hwnd;
    HICON hIcon;                    /* that window's own */
    WCHAR szName[80];
} ITEM;

static const WCHAR c_szClass[] = L"PMShellMinimized";

static HWND          s_hwnd;
static HWINEVENTHOOK s_hHook;
static HFONT         s_hFont;
static ITEM          s_aItems[ITEMS_MAX];
static UINT          s_cItems;
static HWND          s_hwndChosen;  /* clicked once */
static SIZE          s_sizeItem;
static UINT          s_cColumns = 1;
static COLORREF      s_crClear;     /* what is painted in it is not there */

static BOOL IsHere(HWND hwnd)
{
    UINT i;

    for (i = 0; i < s_cItems; i++)
    {
        if (s_aItems[i].hwnd == hwnd)
            return TRUE;
    }

    return FALSE;
}

/* A program that does not answer must not hold the others up. */
static HICON GetLargeIcon(HWND hwnd)
{
    DWORD_PTR dwIcon = 0;

    if (!SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_MS, &dwIcon) ||
        dwIcon == 0)
        dwIcon = GetClassLongPtrW(hwnd, GCLP_HICON);

    return dwIcon ? (HICON)dwIcon : LoadIconW(NULL, IDI_APPLICATION);
}

/* From left to right, and those that find no room in the row above. */
static void GetItemRect(UINT iItem, UINT cRows, RECT *prc)
{
    SetRect(prc, 0, 0, s_sizeItem.cx, s_sizeItem.cy);
    OffsetRect(prc, (int)(iItem % s_cColumns) * s_sizeItem.cx, (int)(cRows - 1 - iItem / s_cColumns) * s_sizeItem.cy);
}

static UINT CountPlaces(void)
{
    return min(s_cItems, ROWS_MAX * s_cColumns);
}

static UINT CountRows(void)
{
    return (CountPlaces() + s_cColumns - 1) / s_cColumns;
}

/* Whether this place has the icon for all that find none. */
static BOOL IsMore(UINT iPlace)
{
    return s_cItems > CountPlaces() && iPlace == CountPlaces() - 1;
}

/* That icon stands for the window it is in. */
static void GetMore(ITEM *pItem)
{
    pItem->hwnd = s_hwnd;
    pItem->hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_TASKS));
    wnsprintfW(pItem->szName, ARRAYSIZE(pItem->szName), Str_Load(IDS_MINIMIZEDMORE), s_cItems - CountPlaces() + 1);
}

static void Place(void)
{
    RECT rcWork;
    int cx, cy;

    if (s_cItems == 0)
    {
        ShowWindow(s_hwnd, SW_HIDE);
        return;
    }

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    s_cColumns = (UINT)max((rcWork.right - rcWork.left) / s_sizeItem.cx, 1);
    cx = (int)min(CountPlaces(), s_cColumns) * s_sizeItem.cx;
    cy = (int)CountRows() * s_sizeItem.cy;
    SetWindowPos(s_hwnd, HWND_BOTTOM, rcWork.left, rcWork.bottom - cy, cx, cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(s_hwnd, NULL, TRUE);
}

/* They keep their places: one that is gone leaves, and a new one comes last. */
static void Look(void)
{
    HWND ahwnd[TASKS_MAX];
    WCHAR szName[ARRAYSIZE(s_aItems[0].szName)];
    UINT cTasks = Tasks_List(ahwnd, ARRAYSIZE(ahwnd));
    UINT c = 0;
    UINT i;
    BOOL fChanged = FALSE;

    for (i = 0; i < s_cItems; i++)
    {
        if (!IsIconic(s_aItems[i].hwnd) || !Tasks_IsTask(s_aItems[i].hwnd))
            continue;

        s_aItems[c] = s_aItems[i];
        Tasks_GetName(s_aItems[c].hwnd, szName, ARRAYSIZE(szName));
        if (lstrcmpW(szName, s_aItems[c].szName) != 0)
        {
            Str_Copy(s_aItems[c].szName, ARRAYSIZE(s_aItems[c].szName), szName);
            fChanged = TRUE;
        }
        c++;
    }
    fChanged |= c != s_cItems;
    s_cItems = c;

    for (i = 0; i < cTasks && s_cItems < ITEMS_MAX; i++)
    {
        if (!IsIconic(ahwnd[i]) || IsHere(ahwnd[i]))
            continue;

        s_aItems[s_cItems].hwnd = ahwnd[i];
        s_aItems[s_cItems].hIcon = GetLargeIcon(ahwnd[i]);
        Tasks_GetName(ahwnd[i], s_aItems[s_cItems].szName, ARRAYSIZE(s_aItems[0].szName));
        s_cItems++;
        fChanged = TRUE;
    }

    if (fChanged)
        Place();
}

void Minimized_LookSoon(void)
{
    if (s_hwnd != NULL)
        SetTimer(s_hwnd, IDT_LOOK, LOOK_MS, NULL);
}

void Minimized_OnShellHook(WPARAM nCode, HWND hwnd)
{
    if (nCode == HSHELL_WINDOWCREATED ? IsIconic(hwnd) : IsHere(hwnd))
        Minimized_LookSoon();
}

static void CALLBACK OnMinimize(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject, LONG idChild,
    DWORD idThread, DWORD dwTime)
{
    (void)hHook;
    (void)dwEvent;
    (void)hwnd;
    (void)idObject;
    (void)idChild;
    (void)idThread;
    (void)dwTime;
    Minimized_LookSoon();
}

/* ---- The window ---- */

/* What the sizes and the colours of Windows are now. */
static void TakeMetrics(void)
{
    LOGFONTW lf;
    HFONT hOld;
    TEXTMETRICW tm;
    HDC hdc;

    if (s_hFont != NULL)
        DeleteObject(s_hFont);
    s_hFont = SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof(lf), &lf, 0) ? CreateFontIndirectW(&lf) : NULL;

    hdc = GetDC(s_hwnd);
    hOld = SelectObject(hdc, s_hFont != NULL ? (HGDIOBJ)s_hFont : GetStockObject(DEFAULT_GUI_FONT));
    GetTextMetricsW(hdc, &tm);
    SelectObject(hdc, hOld);
    ReleaseDC(s_hwnd, hdc);

    s_sizeItem.cx = max(GetSystemMetrics(SM_CXICONSPACING), GetSystemMetrics(SM_CXICON) + 2 * GAP);
    s_sizeItem.cy = GetSystemMetrics(SM_CYICON) + NAME_LINES * tm.tmHeight + 4 * GAP;

    /* Nearly the colour behind it, for the soft edges of the icons, and none of those a name is painted in. */
    s_crClear = GetSysColor(COLOR_BACKGROUND) ^ RGB(1, 1, 1);
    SetLayeredWindowAttributes(s_hwnd, s_crClear, 0, LWA_COLORKEY);
}

static void PaintItem(HDC hdc, const ITEM *pItem, const RECT *prcItem)
{
    BOOL fChosen = pItem->hwnd == s_hwndChosen;
    int cxIcon = GetSystemMetrics(SM_CXICON);
    int cyIcon = GetSystemMetrics(SM_CYICON);
    UINT uFormat = DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS | DT_NOPREFIX;
    RECT rcName, rcRoom;
    int cxName, cyName;

    DrawIconEx(hdc, (prcItem->left + prcItem->right - cxIcon) / 2, prcItem->top + GAP, pItem->hIcon, cxIcon, cyIcon, 0,
        NULL, DI_NORMAL);

    rcRoom = *prcItem;
    InflateRect(&rcRoom, -GAP, 0);
    rcRoom.top += cyIcon + 2 * GAP;
    rcRoom.bottom -= GAP;

    /* The name is on a field of its own, only as large as it is. */
    rcName = rcRoom;
    DrawTextW(hdc, pItem->szName, -1, &rcName, uFormat | DT_CALCRECT);
    cxName = min(rcName.right - rcName.left + 2 * GAP, rcRoom.right - rcRoom.left);
    cyName = min(rcName.bottom - rcName.top, rcRoom.bottom - rcRoom.top);
    rcName.left = (rcRoom.left + rcRoom.right - cxName) / 2;
    rcName.right = rcName.left + cxName;
    rcName.top = rcRoom.top;
    rcName.bottom = rcName.top + cyName;

    FillRect(hdc, &rcName, GetSysColorBrush(fChosen ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    SetTextColor(hdc, GetSysColor(fChosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextW(hdc, pItem->szName, -1, &rcName, uFormat);
}

static void Paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HBRUSH hbrClear;
    HFONT hOld;
    ITEM more;
    RECT rc;
    UINT i;
    HDC hdc = BeginPaint(hwnd, &ps);

    hbrClear = CreateSolidBrush(s_crClear);
    FillRect(hdc, &ps.rcPaint, hbrClear);
    DeleteObject(hbrClear);

    hOld = SelectObject(hdc, s_hFont != NULL ? (HGDIOBJ)s_hFont : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(hdc, TRANSPARENT);
    GetMore(&more);
    for (i = 0; i < CountPlaces(); i++)
    {
        GetItemRect(i, CountRows(), &rc);
        PaintItem(hdc, IsMore(i) ? &more : &s_aItems[i], &rc);
    }
    SelectObject(hdc, hOld);
    EndPaint(hwnd, &ps);
}

static HWND GetItemAt(LPARAM lParam)
{
    POINT pt;
    RECT rc;
    UINT i;

    pt.x = (short)LOWORD(lParam);
    pt.y = (short)HIWORD(lParam);
    for (i = 0; i < CountPlaces(); i++)
    {
        GetItemRect(i, CountRows(), &rc);
        if (PtInRect(&rc, pt))
            return IsMore(i) ? s_hwnd : s_aItems[i].hwnd;
    }

    return NULL;
}

static LRESULT CALLBACK MinimizedWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_PAINT:
        Paint(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        KillTimer(hwnd, IDT_LOOK);
        Look();
        return 0;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_LBUTTONDOWN:
        s_hwndChosen = GetItemAt(lParam);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;

    case WM_LBUTTONDBLCLK:
        s_hwndChosen = NULL;
        if (GetItemAt(lParam) == hwnd)
            Switcher_Step(1, TRUE);
        else if (GetItemAt(lParam) != NULL)
            Desks_SwitchTo(GetItemAt(lParam));
        return 0;

    case WM_WINDOWPOSCHANGING:
        ((WINDOWPOS *)lParam)->hwndInsertAfter = HWND_BOTTOM;
        return 0;

    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
        TakeMetrics();
        Place();
        break;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

void Minimized_Start(void)
{
    static BOOL s_fRegistered;
    WNDCLASSW wc;

    if (s_hwnd != NULL)
        return;

    if (!s_fRegistered)
    {
        ZeroMemory(&wc, sizeof(wc));
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = MinimizedWndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = c_szClass;
        s_fRegistered = RegisterClassW(&wc) != 0;
    }

    s_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, c_szClass, NULL, WS_POPUP,
        0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwnd == NULL)
        return;

    TakeMetrics();
    s_hHook = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, NULL, OnMinimize, 0, 0,
        WINEVENT_OUTOFCONTEXT);
    Look();
}

void Minimized_Stop(void)
{
    if (s_hHook != NULL)
        UnhookWinEvent(s_hHook);
    s_hHook = NULL;

    if (s_hwnd != NULL)
        DestroyWindow(s_hwnd);
    s_hwnd = NULL;
    s_cItems = 0;

    if (s_hFont != NULL)
        DeleteObject(s_hFont);
    s_hFont = NULL;
}
