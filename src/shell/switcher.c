/*
 * SWITCHER.C
 *   Alt+Tab when PMShell is the shell: a list of the open windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "switcher.h"
#include "arrange.h"
#include "a11y.h"
#include "attention.h"
#include "desks.h"
#include "hotkeys.h"
#include "settings.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"

#define TASKS_MAX       1024
#define ROWS_MAX        20
#define LIST_CX         480
#define DESKS_GAP       6
#define NEW_MARGIN      6       /* around the button under the lists */
#define NEW_PADDING     12      /* and around its words */
#define WAKE_MS         10      /* for a screen reader to wake up in, as in group.c */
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
static HWND    s_hwndDesks;         /* above it the desktops, in the list that stays, if there is more than one */
static HWND    s_hwndNew;           /* and below it "New desktop", if one more is allowed */
static UINT    s_nDesk;             /* whose windows are listed */
static HWND    s_hwndNext;          /* the list that gets the keyboard from the window */
static HWND    s_hwndBefore;        /* what was in front */
static BOOL    s_fShown;
static DWORD   s_dwOpened;
static BOOL    s_fStays;
static WNDPROC s_pfnListView;
static WNDPROC s_pfnDesks;
static WNDPROC s_pfnNew;
static HWND    s_ahwnd[TASKS_MAX];
static UINT    s_cTasks;
static BOOL    s_fFrontLeftOut;     /* PMShell is in front, and not in the list */

/*
 * The item with the focus mark is the chosen one. It is not also selected:
 * a screen reader would say so after every name.
 */
static int GetFocused(HWND hwndList)
{
    return ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);
}

static void GoToItem(HWND hwndList, UINT iItem)
{
    ListView_SetItemState(hwndList, (int)iItem, LVIS_FOCUSED, LVIS_FOCUSED);
    ListView_EnsureVisible(hwndList, (int)iItem, FALSE);
}

static int Chosen(void)
{
    return GetFocused(s_hwndList);
}

static void ChooseItem(UINT iTask)
{
    GoToItem(s_hwndList, iTask);
}

/*
 * From one list to the other, by way of the window: a list tells of the
 * keyboard twice, and a screen reader would read the item twice; see
 * GroupWnd_TakeFocus.
 */
static void GoToList(HWND hwndList)
{
    s_hwndNext = hwndList;
    SetFocus(s_hwnd);
    s_hwndNext = NULL;
}

/* Round the desktops, the windows if there are any, and the button. */
static void GoOn(int nStep)
{
    HWND ahwnd[3];
    HWND hwndFocus = GetFocus();
    int c = 0;
    int i;

    ahwnd[c++] = s_hwndDesks;
    if (s_cTasks > 0)
        ahwnd[c++] = s_hwndList;
    if (s_hwndNew != NULL)
        ahwnd[c++] = s_hwndNew;

    for (i = 0; i < c - 1 && ahwnd[i] != hwndFocus; i++)
        ;
    i = (i + c + nStep) % c;
    if (ahwnd[i] != hwndFocus)
        GoToList(ahwnd[i]);
}

static void OnTabKey(void)
{
    GoOn(GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
}

static void NameDesks(void);
static void ShowDesk(UINT nDesk);
static BOOL OnLetter(WPARAM wParam);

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

    if (hwndTarget != NULL && Desks_GetOf(hwndTarget) != 0)
        Desks_GoFrom(s_hwndBefore, Desks_GetOf(hwndTarget), hwndTarget);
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
    return s_cTasks > 0 ? (iTask + s_cTasks + nStep) % s_cTasks : 0;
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

/* The windows in the list are cascaded or tiled, and the user is back where they were. */
static void Arrange(int nHow)
{
    /* Those of another desktop are hidden. */
    if (s_nDesk == Desks_Current() && g_sysint.ArrangeWindows(s_ahwnd, s_cTasks, nHow) > 0)
        Switcher_Cancel();
    else
        Msg_Show(s_hwnd, IDS_NOTHINGTOARRANGE, NULL, NULL, MB_OK | MB_ICONINFORMATION);
}

/* What stands in the lines of the desktops: the number of windows changes. */
static void NameDesks(void)
{
    WCHAR szLine[64];
    WCHAR *pch;
    UINT n;

    for (n = 1; n <= Desks_Count(); n++)
    {
        /* The mark for the letter is for a menu. */
        Desks_GetLine(n, szLine, ARRAYSIZE(szLine));
        pch = StrChrW(szLine, L'&');
        if (pch != NULL)
            MoveMemory(pch, pch + 1, (UINT)lstrlenW(pch) * sizeof(WCHAR));
        ListView_SetItemText(s_hwndDesks, (int)n - 1, 0, szLine);
    }
}

/* Those that are gone leave the list; the one after takes the place of the chosen one. */
static void RemoveClosed(void)
{
    int iChosen = Chosen();
    UINT cBefore = s_cTasks;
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

    if (s_cTasks == cBefore)
        return;

    if (s_hwndDesks != NULL)
        NameDesks();
    if (s_cTasks == 0 && s_hwndDesks == NULL)
        Switcher_Cancel();
    else if (s_cTasks == 0 && GetFocus() == s_hwndList)
        GoToList(s_hwndDesks);
    else if (s_cTasks == 0)
        return;
    else if (Chosen() != min(iChosen, (int)s_cTasks - 1))
        ChooseItem((UINT)min(iChosen, (int)s_cTasks - 1));
}

/* TRUE if the key means something in the list. Alt is down as a rule. */
static BOOL OnKey(UINT vkKey)
{
    switch (vkKey)
    {
    case VK_TAB:
        if (s_hwndDesks != NULL)
            OnTabKey();
        else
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

    case VK_F4:
    case VK_F5:
        /* As for the groups of PMShell. With Alt held F4 is not ours. */
        if (GetKeyState(VK_SHIFT) >= 0 || GetKeyState(VK_MENU) < 0)
            break;
        Arrange(vkKey == VK_F5 ? ARRANGE_CASCADE : ARRANGE_TILE);
        return TRUE;
    }

    return FALSE;
}

/* The menu of the list that stays. While Alt is held there is no time for one. */
static void ShowMenu(LPARAM lParam)
{
    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    HMENU hMenu = LoadMenuW(g_hInst, MAKEINTRESOURCEW(IDM_TASKMENU));
    HWND hwnd = s_hwnd;
    RECT rc;
    UINT id;

    if (hMenu == NULL)
        return;

    if (lParam == -1)
    {
        SetRectEmpty(&rc);
        if (Chosen() >= 0)
            ListView_GetItemRect(s_hwndList, Chosen(), &rc, LVIR_LABEL);
        pt.x = rc.left;
        pt.y = rc.bottom;
        ClientToScreen(s_hwndList, &pt);
    }

    id = (UINT)TrackPopupMenu(GetSubMenu(hMenu, 0), TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(hMenu);

    /* Something else may have come to the front, and the list is gone. */
    if (s_hwnd != hwnd)
        return;

    switch (id)
    {
    case IDM_TASK_SWITCH:   Choose();                       break;
    case IDM_TASK_CLOSE:    AskToClose();                   break;
    case IDM_TASK_CASCADE:  Arrange(ARRANGE_CASCADE);       break;
    case IDM_TASK_TILE:     Arrange(ARRANGE_TILE);          break;
    case IDM_TASK_BESIDE:   Arrange(ARRANGE_SIDEBYSIDE);    break;
    }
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

    case WM_CONTEXTMENU:
        if (s_fStays)
            ShowMenu(lParam);
        return 0;

    case WM_SYSCHAR:
        /* The default answers any other letter with Alt with a beep. */
        OnLetter(wParam);
        return 0;
    }

    return CallWindowProcW(s_pfnListView, hwnd, uMsg, wParam, lParam);
}

static void Show(void)
{
    s_fShown = TRUE;
    ShowWindow(s_hwnd, SW_SHOW);
    SetForegroundWindow(s_hwnd);
    SetFocus(s_hwndDesks != NULL ? s_hwndDesks : s_hwndList);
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

/* As to a desktop with nothing on it: the list goes first, and what was in front before it is gone back to later. */
static void MakeDesk(void)
{
    CloseAndGo(NULL);
    Desks_NewFrom(s_hwndBefore);
}

static LRESULT CALLBACK SwitcherWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_SETFOCUS:
        if (s_hwndNext != NULL)
            Sleep(WAKE_MS);
        if (s_hwndNext != NULL || s_hwndDesks != NULL || s_hwndList != NULL)
            SetFocus(s_hwndNext != NULL ? s_hwndNext : s_hwndDesks != NULL ? s_hwndDesks : s_hwndList);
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
        if (((const NMHDR *)lParam)->hwndFrom == s_hwndDesks)
        {
            if (((const NMHDR *)lParam)->code == NM_CLICK && GetFocused(s_hwndDesks) >= 0)
                ShowDesk((UINT)GetFocused(s_hwndDesks) + 1);
            return 0;
        }
        if (((const NMHDR *)lParam)->hwndFrom != s_hwndList)
            return 0;
        if (((const NMHDR *)lParam)->code == NM_CUSTOMDRAW)
            return OnCustomDraw((NMLVCUSTOMDRAW *)lParam);
        if (((const NMHDR *)lParam)->code == NM_CLICK && hwnd == s_hwnd)
            Choose();
        return 0;

    case WM_COMMAND:
        if ((HWND)lParam == s_hwndNew && HIWORD(wParam) == BN_CLICKED && hwnd == s_hwnd)
            MakeDesk();
        return 0;

    case WM_CTLCOLORBTN:
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);

    case WM_DESTROY:
        A11y_ClearName(s_hwndList);
        if (s_hwndDesks != NULL)
            A11y_ClearName(s_hwndDesks);
        s_hwndList = s_hwndDesks = s_hwndNew = NULL;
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

/*
 * A list has a header even when none is shown, and a screen reader would
 * count it as one more window. It goes beside the list.
 */
static void SetUpList(HWND hwndList)
{
    HWND hwndHeader;
    LVCOLUMNW lvc;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_FULLROWSELECT);
    lvc.mask = LVCF_WIDTH;
    lvc.cx = LIST_CX - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);

    hwndHeader = ListView_GetHeader(hwndList);
    if (hwndHeader != NULL)
    {
        ShowWindow(hwndHeader, SW_HIDE);
        SetParent(hwndHeader, GetParent(hwndList));
    }
}

static void FillList(void)
{
    HIMAGELIST himl = ImageList_Create(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        ILC_COLOR32 | ILC_MASK, (int)s_cTasks, 1);
    WCHAR szTitle[256];
    LVITEMW lvi;
    DWORD dwBegan = GetTickCount();
    UINT i;

    /* The list view frees the images with itself, but not those it had before. */
    ListView_DeleteAllItems(s_hwndList);
    himl = ListView_SetImageList(s_hwndList, himl, LVSIL_SMALL);
    if (himl != NULL)
        ImageList_Destroy(himl);
    himl = ListView_GetImageList(s_hwndList, LVSIL_SMALL);

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.pszText = szTitle;

    for (i = 0; i < s_cTasks; i++)
    {
        Attention_GetName(s_ahwnd[i], szTitle, ARRAYSIZE(szTitle));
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

static int GetListHeight(HWND hwndList)
{
    RECT rcRow;

    SetRectEmpty(&rcRow);
    ListView_GetItemRect(hwndList, 0, &rcRow, LVIR_BOUNDS);
    return min(ListView_GetItemCount(hwndList), ROWS_MAX) * (rcRow.bottom - rcRow.top) + 4;
}

/* What the button needs for its words, in the font of the lists. */
static SIZE GetNewSize(void)
{
    SIZE size = { 0, 0 };
    WCHAR szText[64];
    HFONT hFontOld;
    HDC hdc = GetDC(s_hwndNew);

    GetWindowTextW(s_hwndNew, szText, ARRAYSIZE(szText));
    hFontOld = SelectObject(hdc, (HFONT)SendMessageW(s_hwndNew, WM_GETFONT, 0, 0));
    GetTextExtentPoint32W(hdc, szText, lstrlenW(szText), &size);
    SelectObject(hdc, hFontOld);
    ReleaseDC(s_hwndNew, hdc);

    size.cx += 2 * NEW_PADDING;
    size.cy += NEW_PADDING;
    return size;
}

/* As high as the lists and the button need, in the middle of the screen. */
static void Place(HWND hwnd)
{
    int cyDesks = s_hwndDesks != NULL ? GetListHeight(s_hwndDesks) + DESKS_GAP : 0;
    int cyNew = 0;
    SIZE sizeNew;
    int cyList = GetListHeight(s_hwndList);
    RECT rcWork, rc;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    if (s_hwndNew != NULL)
    {
        sizeNew = GetNewSize();
        cyNew = sizeNew.cy + 2 * NEW_MARGIN;
        MoveWindow(s_hwndNew, NEW_MARGIN, cyDesks + cyList + NEW_MARGIN, sizeNew.cx, sizeNew.cy, TRUE);
    }
    SetRect(&rc, 0, 0, LIST_CX, cyDesks + cyList + cyNew);
    if (s_hwndDesks != NULL)
        MoveWindow(s_hwndDesks, 0, 0, LIST_CX, cyDesks - DESKS_GAP, TRUE);
    MoveWindow(s_hwndList, 0, cyDesks, LIST_CX, cyList, TRUE);
    AdjustWindowRectEx(&rc, WS_POPUP | WS_DLGFRAME, FALSE, WS_EX_TOPMOST | WS_EX_TOOLWINDOW);

    SetWindowPos(hwnd, HWND_TOPMOST,
        (rcWork.left + rcWork.right - (rc.right - rc.left)) / 2,
        (rcWork.top + rcWork.bottom - (rc.bottom - rc.top)) / 2,
        rc.right - rc.left, rc.bottom - rc.top, SWP_NOACTIVATE);
}

/* ---- The desktops ---- */

/* PMShell itself, if the user wants it so; but with no other window the key would do nothing. */
static void LeaveOutFrame(void)
{
    UINT i;

    /* With a dialog of its own open it stays: one could not get back to that. */
    s_fFrontLeftOut = FALSE;
    if (g_settings.nAltTab != ALTTAB_WITHOUT || !g_sysint.IsShell() || s_cTasks < 2 || !IsWindowEnabled(g_hwndFrame))
        return;

    for (i = 0; i < s_cTasks && s_ahwnd[i] != g_hwndFrame; i++)
        ;
    if (i == s_cTasks)
        return;

    s_cTasks--;
    MoveMemory(&s_ahwnd[i], &s_ahwnd[i + 1], (s_cTasks - i) * sizeof(s_ahwnd[0]));
    s_fFrontLeftOut = (i == 0);
}

/* The windows of one: of this one those that are on the screen, of another one those that are hidden for it. */
static void ListTasks(UINT nDesk)
{
    UINT c, i;

    s_nDesk = nDesk;
    if (nDesk == Desks_Current())
    {
        s_cTasks = Tasks_List(s_ahwnd, TASKS_MAX);
        LeaveOutFrame();
        return;
    }

    c = Desks_ListAway(s_ahwnd, TASKS_MAX);
    s_cTasks = 0;
    for (i = 0; i < c; i++)
    {
        if (Desks_GetOf(s_ahwnd[i]) == nDesk)
            s_ahwnd[s_cTasks++] = s_ahwnd[i];
    }
}

/* The list below is that of this one now, and the keyboard goes there. With nothing in it one can only go to it. */
static void ShowDesk(UINT nDesk)
{
    if (nDesk != s_nDesk || s_cTasks == 0)
    {
        ListTasks(nDesk);
        if (s_cTasks == 0)
        {
            CloseAndGo(NULL);
            Desks_GoFrom(s_hwndBefore, nDesk, NULL);
            return;
        }

        ListView_SetItemState(s_hwndDesks, (int)nDesk - 1, LVIS_SELECTED, LVIS_SELECTED);
        FillList();
        Place(s_hwnd);
        ChooseItem(0);
    }

    if (s_cTasks > 0)
        GoToList(s_hwndList);
}

/* The arrows only go through them; which one is selected, and has its windows below, changes with Enter. */
static BOOL OnDesksKey(UINT vkKey)
{
    UINT cDesks = (UINT)ListView_GetItemCount(s_hwndDesks);
    UINT iDesk = (UINT)max(GetFocused(s_hwndDesks), 0);

    if (cDesks == 0)
        return FALSE;

    switch (vkKey)
    {
    case VK_DOWN:
    case VK_RIGHT:
        GoToItem(s_hwndDesks, (iDesk + 1) % cDesks);
        return TRUE;

    case VK_UP:
    case VK_LEFT:
        GoToItem(s_hwndDesks, (iDesk + cDesks - 1) % cDesks);
        return TRUE;

    case VK_HOME:
        GoToItem(s_hwndDesks, 0);
        return TRUE;

    case VK_END:
        GoToItem(s_hwndDesks, cDesks - 1);
        return TRUE;

    case VK_RETURN:
    case VK_SPACE:
        ShowDesk(iDesk + 1);
        return TRUE;

    case VK_TAB:
        OnTabKey();
        return TRUE;

    case VK_ESCAPE:
        Switcher_Cancel();
        return TRUE;
    }

    return FALSE;
}

static LRESULT CALLBACK DesksProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if ((uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN) && OnDesksKey((UINT)wParam))
        return 0;
    if (uMsg == WM_SYSCHAR)
        OnLetter(wParam);
    if (uMsg == WM_SYSCHAR || ((uMsg == WM_KEYUP || uMsg == WM_SYSKEYUP) && wParam == VK_MENU))
        return 0;

    return CallWindowProcW(s_pfnDesks, hwnd, uMsg, wParam, lParam);
}

/* ---- The button ---- */

/* Alt with the letter that is underlined in the words of the button. */
static BOOL OnLetter(WPARAM wParam)
{
    const WCHAR *pch = StrChrW(Str_Load(IDS_DESKNEW), L'&');

    if (s_hwndNew == NULL || pch == NULL || CharUpperW((LPWSTR)(UINT_PTR)LOWORD(wParam)) != CharUpperW((LPWSTR)(UINT_PTR)pch[1]))
        return FALSE;

    MakeDesk();
    return TRUE;
}

/* This is no dialog: but for Space, which the button knows itself, its keys are dealt with here. */
static BOOL OnNewKey(UINT vkKey)
{
    switch (vkKey)
    {
    case VK_RETURN:
        MakeDesk();
        return TRUE;

    case VK_TAB:
        OnTabKey();
        return TRUE;

    case VK_DOWN:
    case VK_RIGHT:
        GoOn(1);
        return TRUE;

    case VK_UP:
    case VK_LEFT:
        GoOn(-1);
        return TRUE;

    case VK_ESCAPE:
        Switcher_Cancel();
        return TRUE;
    }

    return FALSE;
}

static LRESULT CALLBACK NewProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if ((uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN) && OnNewKey((UINT)wParam))
        return 0;
    if (uMsg == WM_SYSCHAR)
        OnLetter(wParam);
    if (uMsg == WM_SYSCHAR || ((uMsg == WM_KEYUP || uMsg == WM_SYSKEYUP) && wParam == VK_MENU))
        return 0;

    return CallWindowProcW(s_pfnNew, hwnd, uMsg, wParam, lParam);
}

static void OpenNew(HWND hwnd)
{
    s_hwndNew = CreateWindowExW(0, L"BUTTON", Str_Load(IDS_DESKNEW), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, 0, 0, hwnd, NULL, g_hInst, NULL);
    if (s_hwndNew == NULL)
        return;

    s_pfnNew = (WNDPROC)SetWindowLongPtrW(s_hwndNew, GWLP_WNDPROC, (LONG_PTR)NewProc);
    SendMessageW(s_hwndNew, WM_SETFONT, (WPARAM)SendMessageW(s_hwndList, WM_GETFONT, 0, 0), FALSE);

    /* Where the keyboard is and the underlined letter are to be seen: nearly everybody is here by a key. */
    SendMessageW(hwnd, WM_UPDATEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS | UISF_HIDEACCEL), 0);
}

static void OpenDesks(HWND hwnd)
{
    LVITEMW lvi;
    UINT i;

    s_hwndDesks = CreateWindowExW(0, WC_LISTVIEWW, NULL,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, hwnd, NULL, g_hInst, NULL);
    if (s_hwndDesks == NULL)
        return;

    s_pfnDesks = (WNDPROC)SetWindowLongPtrW(s_hwndDesks, GWLP_WNDPROC, (LONG_PTR)DesksProc);
    A11y_SetName(s_hwndDesks, Str_Load(IDS_DESKLIST));
    SetUpList(s_hwndDesks);

    ZeroMemory(&lvi, sizeof(lvi));
    for (i = 0; i < Desks_Count(); i++)
    {
        lvi.iItem = (int)i;
        SendMessageW(s_hwndDesks, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
    }
    NameDesks();
    ListView_SetItemState(s_hwndDesks, (int)s_nDesk - 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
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

    A11y_SetName(s_hwndList, Str_Load(IDS_SWITCHERNAME));
    SetUpList(s_hwndList);
    FillList();
    if (s_fStays && Desks_Count() > 1)
        OpenDesks(hwnd);
    if (s_hwndDesks != NULL && Desks_Count() < (UINT)g_settings.nDesksMost)
        OpenNew(hwnd);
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

    if (s_hwndNew != NULL && GetFocus() == s_hwndNew)
    {
        GoOn(nStep);
        return;
    }

    if (s_hwnd != NULL && s_hwndDesks != NULL && GetFocus() == s_hwndDesks)
    {
        OnDesksKey(nStep > 0 ? VK_DOWN : VK_UP);
        return;
    }

    if (s_hwnd != NULL)
    {
        /* A second Tab: this is no quick tap any more. Chosen first, or the one before is told too. */
        Move(nStep);
        if (!s_fShown)
            Show();
        return;
    }

    s_hwndBefore = g_sysint.GetFront();

    /* Alt+Tab is for this desktop; the list that stays has the others too. */
    ListTasks(Desks_Current());
    if (s_cTasks == 0 && !(fStays && Desks_Count() > 1))
        return;

    /* From the window in front to the one used before it. */
    iTask = Next(0, s_fFrontLeftOut && nStep > 0 ? nStep - 1 : nStep);
    s_fStays = fStays;

    /* A quick tap: Alt is up again, and there is nothing left to choose. */
    if (!fStays && !g_sysint.IsKeyDown(VK_MENU))
        CloseAndGo(s_ahwnd[iTask]);
    else if (Open(iTask) && fStays)
        Show();
}

BOOL Switcher_PreTranslate(const MSG *pmsg)
{
    if (s_hwnd == NULL || (pmsg->hwnd != s_hwnd && pmsg->hwnd != s_hwndList &&
        pmsg->hwnd != s_hwndDesks && pmsg->hwnd != s_hwndNew))
        return FALSE;

    /* None of PMShell's own keys hold here. */
    TranslateMessage(pmsg);
    DispatchMessageW(pmsg);
    return TRUE;
}
