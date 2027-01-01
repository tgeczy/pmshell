/*
 * ICONS.C
 *   The minimized groups, which lie below the open ones as icons.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "icons.h"
#include "backdrop.h"
#include "dpi.h"
#include "frame.h"
#include "group.h"
#include "grouporder.h"
#include "iconrow.h"
#include "pasteitems.h"
#include "resource.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"

static BOOL IsIcon(const PMGROUP *pg)
{
    return pg->hwnd != NULL && IsIconic(pg->hwnd);
}

/* TRUE if the group at this place in the order has a place in the workspace too. */
static BOOL HasPlace(const PMGROUP *pg, int iPlace, const PMGROUP *pgCurrent)
{
    return iPlace < g_settings.nMenuGroups || pg == pgCurrent;
}

/* ---- The row ---- */

static HWND    s_hwnd;
static ICONROW s_row;
static HWND   *s_phwnd;         /* the windows of the groups, as the lines of the row */
static int     s_cItems;
static int     s_cAlloc;
static RECT    s_rcRoom;        /* for the open ones and the row */
static BOOL    s_fShown;

/* NULL if the group has gone and the row does not know it yet. */
static PMGROUP *GetGroup(int i)
{
    return i >= 0 && i < s_cItems && IsWindow(s_phwnd[i]) ? GroupWnd_FromWindow(s_phwnd[i]) : NULL;
}

static void GetName(int i, WCHAR *pszOut, UINT cchOut)
{
    const PMGROUP *pg = GetGroup(i);

    Str_Copy(pszOut, cchOut, pg != NULL ? pg->pszName : L"");
}

static HICON GetIcon(int i)
{
    PMGROUP *pg = GetGroup(i);

    return pg != NULL ? GroupWnd_GetLargeIcon(pg) : NULL;
}

static void Open(int i)
{
    PMGROUP *pg = GetGroup(i);

    if (pg != NULL)
        Workspace_VisitGroup(pg);
}

static void Choose(int i)
{
    const PMGROUP *pg = GetGroup(i);

    if (pg != NULL && pg != Workspace_GetActive())
        SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
    Workspace_FocusActive();
}

/* Files of other programs, see pasteitems.h. */
static BOOL OnList(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    PMGROUP *pg;
    POINT pt;

    (void)lParam;
    if (uMsg != WM_DROPFILES)
        return FALSE;

    /* Not under an open box, which may be about these very items. */
    if (!IsWindowEnabled(g_hwndFrame))
    {
        DragFinish((HDROP)wParam);
        return TRUE;
    }

    DragQueryPoint((HDROP)wParam, &pt);
    ClientToScreen(s_row.hwndList, &pt);
    pg = Icons_FromPoint(pt);
    if (pg != NULL && !pg->fApps && !pg->fResults)
    {
        Frame_Hold(TRUE);
        PasteItems_Drop(g_hwndFrame, pg, (HDROP)wParam);
        Frame_Hold(FALSE);
    }
    else
        DragFinish((HDROP)wParam);
    return TRUE;
}

static const ICONROWOWNER c_owner = {
    IDC_ICONS, IDC_ICONSPREVIOUS, IDC_ICONSNEXT, IDS_ICONLINE, COLOR_APPWORKSPACE, FALSE, FALSE,
    GetName, GetIcon, Open, Choose, NULL, OnList, Backdrop_TakePlain
};

PMGROUP *Icons_FromPoint(POINT pt)
{
    return GetGroup(IconRow_FromPoint(&s_row, pt));
}

void Icons_GetPoint(const PMGROUP *pg, POINT *ppt)
{
    HWND hwnd = g_hwndMDI;
    RECT rc;
    int i;

    for (i = s_cItems - 1; i >= 0 && s_phwnd[i] != pg->hwnd; i--)
        ;

    SetRectEmpty(&rc);
    if (i >= 0 && s_fShown && SendMessageW(s_row.hwndList, LB_GETITEMRECT, (WPARAM)i, (LPARAM)&rc) != LB_ERR)
        hwnd = s_row.hwndList;
    ppt->x = (rc.left + rc.right) / 2;
    ppt->y = (rc.top + rc.bottom) / 2;
    ClientToScreen(hwnd, ppt);
}

static LRESULT CALLBACK RowWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult;
    RECT rc;

    if (IconRow_OnMessage(&s_row, uMsg, wParam, lParam, &lResult))
        return lResult;

    if (uMsg == WM_ERASEBKGND)
    {
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, Backdrop_TakePlain((HDC)wParam));
        return TRUE;
    }

    if (uMsg == WM_CONTEXTMENU)
    {
        /* The button of the mouse has chosen it already. */
        if ((HWND)wParam == s_row.hwndList && Workspace_GetActive() != NULL && IsIcon(Workspace_GetActive()))
            GroupWnd_ShowMenu(Workspace_GetActive(), lParam);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

BOOL Icons_Create(HWND hwndFrame)
{
    static const WCHAR c_szClass[] = L"PMShellGroupIcons";
    WNDCLASSW wc;

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = RowWndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = c_szClass;
    RegisterClassW(&wc);

    s_fShown = FALSE;
    s_cItems = 0;
    s_hwnd = CreateWindowExW(0, c_szClass, Str_Load(IDS_ICONSWORD), WS_CHILD | WS_CLIPCHILDREN, 0, 0, 0, 0, hwndFrame,
        NULL, g_hInst, NULL);
    if (s_hwnd == NULL)
        return FALSE;

    IconRow_Free(&s_row);       /* of a frame before this one */
    if (!IconRow_Create(&s_row, &c_owner, s_hwnd))
        return FALSE;
    DragAcceptFiles(s_row.hwndList, TRUE);
    IconRow_TakeMetrics(&s_row, Dpi_Get());
    return TRUE;
}

/* ---- What is in it, and where it lies ---- */

static void Lay(void)
{
    int cx = s_rcRoom.right - s_rcRoom.left;
    int cy = s_rcRoom.bottom - s_rcRoom.top;
    int cyRow = s_row.sizeItem.cy;

    /* In a window so low the open group is worth more; the keys go through the icons all the same. */
    BOOL fShow = s_fShown && cy >= 2 * cyRow;

    if (fShow)
    {
        IconRow_Place(&s_row, cx);
        SetWindowPos(s_hwnd, NULL, s_rcRoom.left, s_rcRoom.bottom - cyRow, cx, cyRow, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    MoveWindow(g_hwndMDI, s_rcRoom.left, s_rcRoom.top, cx, fShow ? cy - cyRow : cy, TRUE);
    ShowWindow(s_hwnd, fShow ? SW_SHOWNA : SW_HIDE);
}

void Icons_Layout(const RECT *prc)
{
    s_rcRoom = *prc;
    Lay();
    Icons_Update();
}

void Icons_OnNewSizes(void)
{
    if (s_row.hwndList == NULL)
        return;
    IconRow_TakeMetrics(&s_row, Dpi_Get());
    Lay();
    InvalidateRect(s_hwnd, NULL, TRUE);
}

void Icons_Repaint(void)
{
    if (s_hwnd != NULL)
        RedrawWindow(s_hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static BOOL HasRoomFor(int cItems)
{
    HWND *phwnd;

    if (cItems <= s_cAlloc)
        return TRUE;

    phwnd = Mem_Alloc((SIZE_T)cItems * sizeof(*phwnd));
    if (phwnd == NULL)
        return FALSE;
    Mem_Free(s_phwnd);
    s_phwnd = phwnd;
    s_cAlloc = cItems;
    return TRUE;
}

void Icons_Update(void)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgCurrent = Workspace_GetActive();
    BOOL fMaximized = FALSE;
    int iChosen = -1;
    int cBefore = s_cItems;
    BOOL fShow;
    int i;

    if (ppGroups == NULL || s_row.hwndList == NULL || !HasRoomFor((int)g_model.cGroups + 1))
    {
        Mem_Free(ppGroups);
        return;
    }

    s_cItems = 0;
    for (i = 0; i < (int)g_model.cGroups; i++)
    {
        PMGROUP *pg = ppGroups[i];

        if (IsIcon(pg) && HasPlace(pg, i, pgCurrent))
        {
            if (pg == pgCurrent)
                iChosen = s_cItems;
            s_phwnd[s_cItems++] = pg->hwnd;
        }
    }
    Mem_Free(ppGroups);

    /* The search results are no group, but can be put away like one. */
    if (pgCurrent != NULL && pgCurrent->fResults && IsIcon(pgCurrent))
    {
        iChosen = s_cItems;
        s_phwnd[s_cItems++] = pgCurrent->hwnd;
    }

    IconRow_Fill(&s_row, s_cItems, iChosen);

    /* A group that fills the window fills all of it. */
    SendMessageW(g_hwndMDI, WM_MDIGETACTIVE, 0, (LPARAM)&fMaximized);
    fShow = s_cItems > 0 && !fMaximized;
    if (fShow != s_fShown || s_cItems != cBefore)
    {
        s_fShown = fShow;
        Lay();
    }
}

void Icons_UpdateSoon(void)
{
    PostMessageW(g_hwndFrame, WM_UPDATEICONS, 0, 0);
}

/* ---- The keys ---- */

/* The first icon from iPlace on, in steps of nStep; with none left, the user stays. */
static void GoToIcon(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iPlace, int nStep)
{
    for (; iPlace >= 0 && iPlace < (int)g_model.cGroups; iPlace += nStep)
    {
        PMGROUP *pg = ppGroups[iPlace];

        if (IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent))
        {
            SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
            return;
        }
    }
}

/* The next icon after iFrom, going round, whose name begins with the letter. */
static BOOL GoToLetter(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iFrom, WCHAR chLetter)
{
    int cGroups = (int)g_model.cGroups;
    WCHAR szLetter[2];
    int iStep;

    szLetter[0] = chLetter;
    szLetter[1] = L'\0';

    for (iStep = 1; iStep <= cGroups; iStep++)
    {
        int iPlace = (iFrom + iStep) % cGroups;
        const PMGROUP *pg = ppGroups[iPlace];

        if (IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent) && StrCmpNIW(pg->pszName, szLetter, 1) == 0)
        {
            GoToIcon(ppGroups, pgCurrent, iPlace, 1);
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL OnKey(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iCurrent, UINT vkKey)
{
    switch (vkKey)
    {
    case VK_RIGHT:
    case VK_DOWN:
        GoToIcon(ppGroups, pgCurrent, iCurrent + 1, 1);
        return TRUE;

    case VK_LEFT:
    case VK_UP:
        GoToIcon(ppGroups, pgCurrent, iCurrent - 1, -1);
        return TRUE;

    case VK_HOME:
        GoToIcon(ppGroups, pgCurrent, 0, 1);
        return TRUE;

    case VK_END:
        GoToIcon(ppGroups, pgCurrent, (int)g_model.cGroups - 1, -1);
        return TRUE;
    }

    return FALSE;
}

/* The place of the current group in the order; -1 for the search results, so that the first group is next. */
static int FindPlace(PMGROUP **ppGroups, const PMGROUP *pgCurrent)
{
    int i;

    for (i = (int)g_model.cGroups - 1; i >= 0 && ppGroups[i] != pgCurrent; i--)
        ;

    return i;
}

BOOL Icons_Step(BOOL fBack)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgCurrent = Workspace_GetActive();
    int cGroups = (int)g_model.cGroups;
    int iCurrent, iStep;
    BOOL fFound = FALSE;

    if (ppGroups == NULL)
        return FALSE;

    /* From an open group to the first name, or the last; from a name to the one beside it. */
    iCurrent = pgCurrent != NULL && IsIcon(pgCurrent) ? FindPlace(ppGroups, pgCurrent) : -1;
    if (iCurrent < 0 && fBack)
        iCurrent = 0;

    for (iStep = 1; iStep <= cGroups && !fFound; iStep++)
    {
        int iPlace = (iCurrent + (fBack ? cGroups - iStep : iStep)) % cGroups;
        PMGROUP *pg = ppGroups[iPlace];

        if (pg != pgCurrent && IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent))
        {
            SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
            fFound = TRUE;
        }
    }

    Mem_Free(ppGroups);
    return fFound;
}

BOOL Icons_PreTranslate(const MSG *pmsg)
{
    const PMGROUP *pgCurrent;
    PMGROUP **ppGroups;
    int iCurrent;
    BOOL fDone = FALSE;

    if (pmsg->hwnd != g_hwndMDI || g_model.cGroups == 0)
        return FALSE;

    if (pmsg->message != WM_CHAR &&
        (pmsg->message != WM_KEYDOWN || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0))
        return FALSE;

    ppGroups = GroupOrder_Make();
    if (ppGroups == NULL)
        return FALSE;

    pgCurrent = Workspace_GetActive();
    iCurrent = FindPlace(ppGroups, pgCurrent);

    if (pmsg->message == WM_KEYDOWN)
        fDone = OnKey(ppGroups, pgCurrent, iCurrent, (UINT)pmsg->wParam);
    else if (pmsg->wParam > L' ')
        fDone = GoToLetter(ppGroups, pgCurrent, iCurrent, (WCHAR)pmsg->wParam);

    Mem_Free(ppGroups);
    return fDone;
}
