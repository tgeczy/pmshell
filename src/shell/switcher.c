/*
 * SWITCHER.C
 *   Alt+Tab when PMShell is the shell: a list of the open windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "switcher.h"
#include "a11y.h"
#include "attention.h"
#include "desks.h"
#include "hotkeys.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"

#define TASKS_MAX       128
#define ROWS_MAX        20
#define LIST_CX         480
#define IDT_ALTKEY      1
#define ALTKEY_MS       15
#define SHOW_MS         100     /* a tap shorter than this shows no list */
#define ICON_MS         50      /* how long a program may take to hand over its icon */
#define ICONS_MS        200     /* and all of them together */
#define KEY_REPEATS     0x40000000

static const WCHAR c_szClass[] = L"PMShellSwitcher";

/*
 * The list is a list view under the name the switcher of Windows Vista to
 * 8.1 had. Screen readers know it: they leave out the list and read only
 * the window's name and its place, "2 of 5", which is what is wanted when
 * the next Tab may follow at once.
 */
static const WCHAR c_szListClass[] = L"TaskSwitcherWnd";

static HWND    s_hwnd;              /* NULL while there is no list */
static HWND    s_hwndList;
static HWND    s_hwndBefore;        /* what was in front */
static BOOL    s_fShown;
static DWORD   s_dwOpened;
static BOOL    s_fStays;
static WNDPROC s_pfnListView;
static HWND    s_ahwnd[TASKS_MAX];
static UINT    s_cTasks;

/*
 * The item with the focus mark is the chosen one. It is not also selected:
 * a screen reader would say so after every name.
 */
static int Chosen(void)
{
    return ListView_GetNextItem(s_hwndList, -1, LVNI_FOCUSED);
}

static void ChooseItem(UINT iTask)
{
    ListView_SetItemState(s_hwndList, (int)iTask, LVIS_FOCUSED, LVIS_FOCUSED);
    ListView_EnsureVisible(s_hwndList, (int)iTask, FALSE);
}

/* ---- Closing ---- */

/* The new window comes first, or Windows would bring up one of its own choice in between. */
static void CloseAndGo(HWND hwndTarget)
{
    HWND hwnd = s_hwnd;

    s_hwnd = NULL;
    g_sysint.TakeHotKey(HOTKEY_SWITCHCANCEL, MOD_ALT, VK_ESCAPE, FALSE);

    /* It has closed since the list was made: back to the window that was in front. */
    if (hwndTarget != NULL && !IsWindow(hwndTarget))
        hwndTarget = IsWindow(s_hwndBefore) ? s_hwndBefore : s_ahwnd[0];

    if (Desks_GetOf(hwndTarget) != 0)
        Desks_GoTo(Desks_GetOf(hwndTarget), hwndTarget);
    else if (hwndTarget != NULL && IsWindow(hwndTarget))
        g_sysint.SwitchTo(hwndTarget);

    if (hwnd != NULL)
        DestroyWindow(hwnd);
}

void Switcher_Cancel(void)
{
    if (s_hwnd != NULL)
        CloseAndGo(s_hwndBefore);
}

static void Choose(void)
{
    int iTask = Chosen();

    CloseAndGo(iTask >= 0 && (UINT)iTask < s_cTasks ? s_ahwnd[iTask] : s_hwndBefore);
}

/* ---- Moving ---- */

static UINT Next(UINT iTask, int nStep)
{
    return (iTask + s_cTasks + nStep) % s_cTasks;
}

static void Move(int nStep)
{
    ChooseItem(Next((UINT)max(Chosen(), 0), nStep));
}

/* The window may ask first whether to save. It comes to the front with that, and the list goes. */
static void AskToClose(void)
{
    int iTask = Chosen();

    if (iTask >= 0 && (UINT)iTask < s_cTasks)
        g_sysint.CloseWindow(s_ahwnd[iTask]);
}

/* Those that are gone leave the list; the one after takes the place of the chosen one. */
static void RemoveClosed(void)
{
    int iChosen = Chosen();
    UINT i = s_cTasks;

    while (i-- > 0)
    {
        if (IsWindow(s_ahwnd[i]) && (IsWindowVisible(s_ahwnd[i]) || Desks_GetOf(s_ahwnd[i]) != 0))
            continue;

        s_cTasks--;
        MoveMemory(&s_ahwnd[i], &s_ahwnd[i + 1], (s_cTasks - i) * sizeof(s_ahwnd[0]));
        ListView_DeleteItem(s_hwndList, (int)i);
        if ((int)i < iChosen)
            iChosen--;
    }

    if (s_cTasks == 0)
        Switcher_Cancel();
    else if (Chosen() != min(iChosen, (int)s_cTasks - 1))
        ChooseItem((UINT)min(iChosen, (int)s_cTasks - 1));
}

/* TRUE if the key means something in the list. Alt is down as a rule. */
static BOOL OnKey(UINT vkKey)
{
    switch (vkKey)
    {
    case VK_TAB:
        Move(GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
        return TRUE;

    case VK_DOWN:
    case VK_RIGHT:
        Move(1);
        return TRUE;

    case VK_UP:
    case VK_LEFT:
        Move(-1);
        return TRUE;

    case VK_HOME:
        ChooseItem(0);
        return TRUE;

    case VK_END:
        ChooseItem(s_cTasks - 1);
        return TRUE;

    case VK_RETURN:
    case VK_SPACE:
        Choose();
        return TRUE;

    case VK_ESCAPE:
        Switcher_Cancel();
        return TRUE;

    case VK_DELETE:
        AskToClose();
        return TRUE;
    }

    return FALSE;
}

/* ---- The window ---- */

static LRESULT CALLBACK ListProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        /* Held down, Delete would close the next one, and the next. */
        if (wParam == VK_DELETE && (lParam & KEY_REPEATS))
            return 0;
        if (OnKey((UINT)wParam))
            return 0;
        break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wParam == VK_MENU)
        {
            if (!s_fStays && s_hwnd != NULL)
                Choose();
            /* Not passed on: Alt by itself would open the window's menu. */
            return 0;
        }
        break;

    case WM_SYSCHAR:
        /* The default answers a letter with Alt with a beep. */
        return 0;
    }

    return CallWindowProcW(s_pfnListView, hwnd, uMsg, wParam, lParam);
}

static void Show(void)
{
    s_fShown = TRUE;
    ShowWindow(s_hwnd, SW_SHOW);
    SetForegroundWindow(s_hwnd);
    if (s_hwndList != NULL)
        SetFocus(s_hwndList);
}

/* The chosen item in the colours of a selected one. */
static LRESULT OnCustomDraw(NMLVCUSTOMDRAW *pcd)
{
    if (pcd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;

    if (pcd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && (int)pcd->nmcd.dwItemSpec == Chosen())
    {
        pcd->clrText = GetSysColor(COLOR_HIGHLIGHTTEXT);
        pcd->clrTextBk = GetSysColor(COLOR_HIGHLIGHT);
    }

    return CDRF_DODEFAULT;
}

/* The release of Alt is not sent to the list if it came before the list had the keyboard. */
static void OnTimer(void)
{
    if (!s_fStays && !g_sysint.IsKeyDown(VK_MENU))
        Choose();
    else if (!s_fShown && GetTickCount() - s_dwOpened >= SHOW_MS)
        Show();
    else
        RemoveClosed();
}

static LRESULT CALLBACK SwitcherWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_SETFOCUS:
        if (s_hwndList != NULL)
            SetFocus(s_hwndList);
        return 0;

    case WM_ACTIVATE:
        /* Something else came to the front by itself. Let it. */
        if (LOWORD(wParam) == WA_INACTIVE && hwnd == s_hwnd)
        {
            s_hwndBefore = NULL;
            Switcher_Cancel();
            return 0;
        }
        break;

    case WM_TIMER:
        if (wParam == IDT_ALTKEY && hwnd == s_hwnd)
            OnTimer();
        return 0;

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->code == NM_CUSTOMDRAW)
            return OnCustomDraw((NMLVCUSTOMDRAW *)lParam);
        if (((const NMHDR *)lParam)->code == NM_CLICK && hwnd == s_hwnd)
            Choose();
        return 0;

    case WM_DESTROY:
        A11y_ClearName(s_hwndList);
        s_hwndList = NULL;
        return 0;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static BOOL RegisterOnce(void)
{
    static BOOL s_fRegistered;
    WNDCLASSW wc;

    if (s_fRegistered)
        return TRUE;

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = SwitcherWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = c_szClass;
    if (!RegisterClassW(&wc) || !GetClassInfoW(NULL, WC_LISTVIEWW, &wc))
        return FALSE;

    s_pfnListView = wc.lpfnWndProc;
    wc.style &= ~(UINT)CS_GLOBALCLASS;
    wc.lpfnWndProc = ListProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = c_szListClass;
    s_fRegistered = RegisterClassW(&wc) != 0;
    return s_fRegistered;
}

/* A program that does not answer must not hold the list up. */
static HICON GetWindowIcon(HWND hwnd, BOOL fAsk)
{
    DWORD_PTR dwIcon = 0;

    if (!fAsk || !SendMessageTimeoutW(hwnd, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_MS, &dwIcon) || dwIcon == 0)
        dwIcon = GetClassLongPtrW(hwnd, GCLP_HICONSM);
    if (dwIcon == 0)
        dwIcon = GetClassLongPtrW(hwnd, GCLP_HICON);

    return dwIcon ? (HICON)dwIcon : LoadIconW(NULL, IDI_APPLICATION);
}

static void FillList(void)
{
    HIMAGELIST himl = ImageList_Create(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        ILC_COLOR32 | ILC_MASK, (int)s_cTasks, 1);
    WCHAR szTitle[256];
    WCHAR szMore[256];
    LVCOLUMNW lvc;
    LVITEMW lvi;
    HWND hwndHeader;
    DWORD dwBegan = GetTickCount();
    UINT i;

    /* The list view frees the images with itself. */
    ListView_SetImageList(s_hwndList, himl, LVSIL_SMALL);

    lvc.mask = LVCF_WIDTH;
    lvc.cx = LIST_CX - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(s_hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);

    /*
     * The list has a header even when none is shown, and a screen reader
     * would count it as one more window. It goes beside the list.
     */
    hwndHeader = ListView_GetHeader(s_hwndList);
    if (hwndHeader != NULL)
    {
        ShowWindow(hwndHeader, SW_HIDE);
        SetParent(hwndHeader, GetParent(s_hwndList));
    }

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.pszText = szTitle;

    for (i = 0; i < s_cTasks; i++)
    {
        szTitle[0] = L'\0';
        Tasks_GetName(s_ahwnd[i], szTitle, ARRAYSIZE(szTitle));
        if (Attention_IsWantedBy(s_ahwnd[i]))
        {
            wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_ATTENTION), szTitle);
            Str_Copy(szTitle, ARRAYSIZE(szTitle), szMore);
        }
        if (Desks_GetOf(s_ahwnd[i]) != 0)
        {
            wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_DESKTASK), szTitle, Desks_GetOf(s_ahwnd[i]));
            Str_Copy(szTitle, ARRAYSIZE(szTitle), szMore);
        }
        lvi.iItem = (int)i;
        lvi.iImage = ImageList_AddIcon(himl, GetWindowIcon(s_ahwnd[i], GetTickCount() - dwBegan < ICONS_MS));

        /* The place in the list is the window's number: one left out would shift the rest. */
        if (SendMessageW(s_hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi) < 0)
        {
            s_cTasks = max(i, 1);
            break;
        }
    }
}

/* As high as the list needs, in the middle of the screen. */
static void Place(HWND hwnd)
{
    int cRows = (int)min(s_cTasks, ROWS_MAX);
    RECT rcWork, rcRow, rc;

    SetRectEmpty(&rcRow);
    ListView_GetItemRect(s_hwndList, 0, &rcRow, LVIR_BOUNDS);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    SetRect(&rc, 0, 0, LIST_CX, cRows * (rcRow.bottom - rcRow.top) + 4);
    MoveWindow(s_hwndList, 0, 0, rc.right, rc.bottom, FALSE);
    AdjustWindowRectEx(&rc, WS_POPUP | WS_DLGFRAME, FALSE, WS_EX_TOPMOST | WS_EX_TOOLWINDOW);

    SetWindowPos(hwnd, HWND_TOPMOST,
        (rcWork.left + rcWork.right - (rc.right - rc.left)) / 2,
        (rcWork.top + rcWork.bottom - (rc.bottom - rc.top)) / 2,
        rc.right - rc.left, rc.bottom - rc.top, SWP_NOACTIVATE);
}

/* Makes the list, hidden, with everything in place before it gets the keyboard. */
static BOOL Open(UINT iTask)
{
    HWND hwnd;

    if (!RegisterOnce())
        return FALSE;

    hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c_szClass, NULL,
        WS_POPUP | WS_DLGFRAME | WS_CLIPCHILDREN, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (hwnd == NULL)
        return FALSE;

    s_hwndList = CreateWindowExW(0, c_szListClass, NULL,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, hwnd, NULL, g_hInst, NULL);
    if (s_hwndList == NULL)
    {
        DestroyWindow(hwnd);
        return FALSE;
    }

    ListView_SetExtendedListViewStyle(s_hwndList, LVS_EX_FULLROWSELECT);
    A11y_SetName(s_hwndList, Str_Load(IDS_SWITCHERNAME));
    FillList();
    Place(hwnd);
    ChooseItem(iTask);

    s_hwnd = hwnd;
    s_fShown = FALSE;
    s_dwOpened = GetTickCount();
    g_sysint.TakeHotKey(HOTKEY_SWITCHCANCEL, MOD_ALT, VK_ESCAPE, TRUE);

    /* Without the clock it would stay hidden, and hold on to the keys. */
    if (!SetTimer(hwnd, IDT_ALTKEY, ALTKEY_MS, NULL))
        Show();
    return TRUE;
}

/* ---- For the rest of the program ---- */

void Switcher_Step(int nStep, BOOL fStays)
{
    UINT iTask;

    if (s_hwnd != NULL)
    {
        /* A second Tab: this is no quick tap any more. Chosen first, or the one before is told too. */
        Move(nStep);
        if (!s_fShown)
            Show();
        return;
    }

    s_hwndBefore = GetForegroundWindow();
    s_cTasks = Tasks_List(s_ahwnd, TASKS_MAX);

    /* Alt+Tab is for this desktop; the list that stays has them all. */
    if (fStays)
        s_cTasks += Desks_ListAway(s_ahwnd + s_cTasks, TASKS_MAX - s_cTasks);
    if (s_cTasks == 0)
        return;

    /* From the window in front to the one used before it. */
    iTask = Next(0, nStep);
    s_fStays = fStays;

    /* A quick tap: Alt is up again, and there is nothing left to choose. */
    if (!fStays && !g_sysint.IsKeyDown(VK_MENU))
        CloseAndGo(s_ahwnd[iTask]);
    else if (Open(iTask) && fStays)
        Show();
}

BOOL Switcher_PreTranslate(const MSG *pmsg)
{
    if (s_hwnd == NULL || (pmsg->hwnd != s_hwnd && pmsg->hwnd != s_hwndList))
        return FALSE;

    /* None of PMShell's own keys hold here. */
    TranslateMessage(pmsg);
    DispatchMessageW(pmsg);
    return TRUE;
}
