/*
 * MINIMIZED.C
 *   The minimized windows along the bottom of the screen.
 *
 *   They fill one row, see iconrow.h. If there are more, a button at each
 *   end turns to those before and after. The keyboard goes through all of
 *   them, and the row follows.
 *
 *   It lies behind all other windows, but for while the keyboard is in it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "minimized.h"
#include "attention.h"
#include "desks.h"
#include "a11y.h"
#include "dpi.h"
#include "iconrow.h"
#include "resource.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"
#include "volumebox.h"

#define ITEMS_MAX       256
#define TASKS_MAX       256
#define LOOK_MS         250         /* a window takes a moment to hide or to show itself */
#define ICON_MS         100
#define ICONS_MS        500         /* for all of them together */
#define IDT_LOOK        1

typedef struct ITEM {
    HWND  hwnd;
    HICON hIcon;                    /* that window's own */
    WCHAR szName[100];
} ITEM;

static const WCHAR c_szClass[] = L"PMShellMinimized";

static HWND          s_hwnd;
static HWINEVENTHOOK s_hHook;
static ITEM          s_aItems[ITEMS_MAX];   /* as the lines of the row */
static int           s_cItems;
static UINT          s_nDpi;        /* of the first screen, where it stands; the main window may be on another */
static BOOL          s_fFront;      /* the keyboard is in it */
static BOOL          s_fOwed;       /* a name has changed meanwhile, and the lines do not have it yet */
static HWND          s_hwndBefore;  /* where the user was */

static void  GetName(int i, WCHAR *pszOut, UINT cchOut);
static HICON GetIcon(int i);
static void  Open(int i);
static void  OnTurned(void);
static BOOL  OnList(UINT uMsg, WPARAM wParam, LPARAM lParam);

static const ICONROWOWNER c_owner = {
    IDC_MINIMIZED, IDC_MINIMIZEDPREVIOUS, IDC_MINIMIZEDNEXT, IDS_MINIMIZEDITEM, COLOR_BACKGROUND, TRUE, TRUE,
    GetName, GetIcon, Open, NULL, OnTurned, OnList, NULL
};

static ICONROW s_row;

/* A program that does not answer must not hold the others up: then it is the icon of its class. */
static HICON GetLargeIcon(HWND hwnd, BOOL fAsk)
{
    DWORD_PTR dwIcon = 0;

    if (!fAsk || !SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_MS, &dwIcon) ||
        dwIcon == 0)
        dwIcon = GetClassLongPtrW(hwnd, GCLP_HICON);

    return dwIcon ? (HICON)dwIcon : LoadIconW(NULL, IDI_APPLICATION);
}

/* ---- The row ---- */

static void GetName(int i, WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, s_aItems[i].szName);
}

static HICON GetIcon(int i)
{
    return s_aItems[i].hIcon;
}

static void Open(int i)
{
    if (i >= 0 && i < s_cItems)
        Desks_SwitchTo(s_aItems[i].hwnd);
}

static void NoteBefore(void)
{
    HWND hwnd = g_sysint.GetFront();

    if (!s_fFront && hwnd != s_hwnd)
        s_hwndBefore = hwnd;
}

/* The button itself keeps nobody. */
static void OnTurned(void)
{
    /* A screen reader presses it without a click, and then nothing has brought the strip to the front. */
    if (s_fFront)
        SetFocus(s_row.hwndList);
    else
    {
        NoteBefore();
        SetForegroundWindow(s_hwnd);
    }
}

static void GoBack(void)
{
    HWND hwnd = s_hwndBefore;

    if (hwnd == NULL || hwnd == s_hwnd || !IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd))
        hwnd = g_hwndFrame;
    g_sysint.SwitchTo(hwnd);
}

static void Place(void)
{
    RECT rcWork;
    int cx;

    if (s_cItems == 0)
    {
        if (s_fFront)
            GoBack();
        ShowWindow(s_hwnd, SW_HIDE);
        return;
    }

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    cx = IconRow_Place(&s_row, rcWork.right - rcWork.left);
    SetWindowPos(s_hwnd, s_fFront ? HWND_TOP : HWND_BOTTOM, rcWork.left, rcWork.bottom - s_row.sizeItem.cy,
        cx, s_row.sizeItem.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    RedrawWindow(s_hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

/* ---- Which there are ---- */

static int Find(HWND hwnd)
{
    int i;

    for (i = s_cItems - 1; i >= 0 && s_aItems[i].hwnd != hwnd; i--)
        ;

    return i;
}

/* They keep their places: one that is gone leaves, and a new one comes last. */
static void Look(void)
{
    HWND ahwnd[TASKS_MAX];
    WCHAR szName[ARRAYSIZE(s_aItems[0].szName)];
    int cTasks = (int)Tasks_List(ahwnd, ARRAYSIZE(ahwnd));
    int iChosen = IconRow_GetChosen(&s_row);
    int iNewChosen = iChosen;
    BOOL fChanged = FALSE;
    BOOL fRenamed = s_fOwed;
    DWORD dwBegan = GetTickCount();
    int c = 0;
    int i;

    for (i = 0; i < s_cItems; i++)
    {
        if (!IsIconic(s_aItems[i].hwnd) || !Tasks_IsTask(s_aItems[i].hwnd))
        {
            /* The user stays on their window, or comes to the one that takes its place. */
            if (i < iChosen)
                iNewChosen--;
            continue;
        }

        s_aItems[c] = s_aItems[i];
        Attention_GetName(s_aItems[c].hwnd, szName, ARRAYSIZE(szName));
        if (lstrcmpW(szName, s_aItems[c].szName) != 0)
        {
            Str_Copy(s_aItems[c].szName, ARRAYSIZE(s_aItems[c].szName), szName);
            fRenamed = TRUE;
        }
        c++;
    }
    fChanged = c != s_cItems;
    s_cItems = c;

    for (i = 0; i < cTasks && s_cItems < ITEMS_MAX; i++)
    {
        if (!IsIconic(ahwnd[i]) || Find(ahwnd[i]) >= 0)
            continue;

        s_aItems[s_cItems].hwnd = ahwnd[i];
        s_aItems[s_cItems].hIcon = GetLargeIcon(ahwnd[i], GetTickCount() - dwBegan < ICONS_MS);
        Attention_GetName(ahwnd[i], s_aItems[s_cItems].szName, ARRAYSIZE(s_aItems[0].szName));
        s_cItems++;
        fChanged = TRUE;
    }

    /* A program that goes on changing its title must not be read out each time to who stands in the list. */
    s_fOwed = fRenamed && !fChanged && s_fFront;
    if (fChanged || (fRenamed && !s_fOwed))
    {
        IconRow_Fill(&s_row, s_cItems, max(0, min(iNewChosen, s_cItems - 1)));
        Place();
    }
}

void Minimized_LookSoon(void)
{
    if (s_hwnd != NULL)
        SetTimer(s_hwnd, IDT_LOOK, LOOK_MS, NULL);
}

void Minimized_OnShellHook(WPARAM nCode, HWND hwnd)
{
    if (nCode == HSHELL_WINDOWCREATED ? IsIconic(hwnd) : Find(hwnd) >= 0)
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

/* ---- The keys, the mouse and the window ---- */

static BOOL OnList(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    int iWas;

    if (uMsg != WM_KEYDOWN)
        return FALSE;

    switch (wParam)
    {
    case VK_RETURN:
        Open(IconRow_GetChosen(&s_row));
        return TRUE;

    case VK_ESCAPE:
        GoBack();
        return TRUE;

    /* There is nowhere else to go: the buttons at the ends are for the mouse, and the arrow keys do without. */
    case VK_TAB:
        iWas = ListView_GetNextItem(s_row.hwndList, -1, LVNI_SELECTED);
        SendMessageW(s_row.hwndList, WM_KEYDOWN, GetKeyState(VK_SHIFT) < 0 ? VK_LEFT : VK_RIGHT, lParam);

        /* At the end: the name once more, and no silence. */
        if (ListView_GetNextItem(s_row.hwndList, -1, LVNI_SELECTED) == iWas)
            A11y_TellListItem(s_row.hwndList);
        return TRUE;
    }
    return FALSE;
}

static void OnActivate(BOOL fActive)
{
    s_fFront = fActive;
    SetWindowPos(s_hwnd, fActive ? HWND_TOP : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (fActive)
        SetFocus(s_row.hwndList);
    else if (s_fOwed)
        Minimized_LookSoon();
}

static LRESULT CALLBACK MinimizedWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult;

    if (IconRow_OnMessage(&s_row, uMsg, wParam, lParam, &lResult))
        return lResult;

    switch (uMsg)
    {
    case WM_TIMER:
        KillTimer(hwnd, IDT_LOOK);
        Look();
        return 0;

    case WM_MOUSEACTIVATE:
        NoteBefore();
        return MA_ACTIVATE;

    case WM_ACTIVATE:
        OnActivate(LOWORD(wParam) != WA_INACTIVE);
        return 0;

    case WM_SETFOCUS:
        SetFocus(s_row.hwndList);
        return 0;

    /* Alt+F4: the icons stay as long as PMShell does. */
    case WM_CLOSE:
        GoBack();
        return 0;

    case WM_WINDOWPOSCHANGING:
        if (!s_fFront)
            ((WINDOWPOS *)lParam)->hwndInsertAfter = HWND_BOTTOM;
        return 0;

    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_DPICHANGED:
        if (uMsg == WM_DPICHANGED && Dpi_IsOne(LOWORD(wParam)))
            s_nDpi = LOWORD(wParam);
        if (s_row.hwndList != NULL)
        {
            IconRow_TakeMetrics(&s_row, s_nDpi);
            Place();
        }
        break;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

BOOL Minimized_PreTranslate(const MSG *pmsg)
{
    if (s_hwnd == NULL || (pmsg->hwnd != s_hwnd && !IsChild(s_hwnd, pmsg->hwnd)))
        return FALSE;

    /* None of PMShell's own keys hold here. */
    TranslateMessage(pmsg);
    DispatchMessageW(pmsg);
    return TRUE;
}

/* ---- From outside ---- */

void Minimized_Show(void)
{
    if (s_hwnd == NULL)
        return;

    /* There already: to the next one, and from the last to the first. */
    if (s_fFront)
    {
        IconRow_Choose(&s_row, (IconRow_GetChosen(&s_row) + 1) % max(1, s_cItems));
        SetForegroundWindow(s_hwnd);
        return;
    }

    Look();
    if (s_cItems == 0)
    {
        VolumeBox_ShowWords(Str_Load(IDS_MINIMIZEDWORD), Str_Load(IDS_MINIMIZEDNONE));
        return;
    }
    NoteBefore();
    SetForegroundWindow(s_hwnd);
    SetFocus(s_row.hwndList);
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
        wc.lpfnWndProc = MinimizedWndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BACKGROUND + 1);
        wc.lpszClassName = c_szClass;
        s_fRegistered = RegisterClassW(&wc) != 0;
    }

    /* Windows itself never brings it to the front, for instance when the last other window closes. */
    s_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c_szClass, Str_Load(IDS_MINIMIZEDWORD),
        WS_POPUP | WS_CLIPCHILDREN, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwnd == NULL)
        return;

    if (!IconRow_Create(&s_row, &c_owner, s_hwnd))
    {
        Minimized_Stop();
        return;
    }
    IconRow_TakeMetrics(&s_row, s_nDpi);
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
    IconRow_Free(&s_row);
    s_cItems = 0;
    s_fOwed = FALSE;
    s_fFront = FALSE;
    s_hwndBefore = NULL;
}
