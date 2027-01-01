/*
 * GROUP.C
 *   One group window: an MDI child that holds a standard list view of
 *   the group's items.
 *
 *   The keyboard always rests on the list, never on the MDI child
 *   around it: a child window with the focus swallows the arrow keys
 *   and gives a screen reader nothing to read. A minimized group has no
 *   list to show and Windows gives a minimized window no keyboard; there
 *   the MDI client holds it, and the workspace lends the client the
 *   group's name so that the user still hears where they are.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "group.h"
#include "frame.h"
#include "a11y.h"
#include "colors.h"
#include "deskmenu.h"
#include "dpi.h"
#include "drag.h"
#include "grouporder.h"
#include "groupcolor.h"
#include "groupicon.h"
#include "icons.h"
#include "itemicons.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"
#include "pasteitems.h"
#include "resultlist.h"

#define WAKE_MS     10      /* for a screen reader to wake up in; see GroupWnd_TakeFocus */
#define EMPTY_TOP   16      /* above the picture of an empty group, */
#define EMPTY_GAP   6       /* and between it and the lines of text */
#define NAME_GAP    8       /* above and below the two lines of a name */

static const WCHAR c_szGroupClass[] = L"PMShellGroup";

/* ---- The list ---- */

static HWND CreateList(HWND hwndGroup, const PMGROUP *pg)
{
    const WCHAR *pszName = Str_Load(pg->fResults ? IDS_LIST_RESULTS : pg->fDesktop ? IDS_LIST_FOLDER : IDS_LIST_GROUP);
    RECT rc;
    HWND hwndList;

    if (pg->fResults)
        return ResultList_Create(hwndGroup, pszName);

    GetClientRect(hwndGroup, &rc);

    hwndList = CreateWindowExW(0, WC_LISTVIEWW, pszName,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP |
        LVS_ICON | LVS_SINGLESEL | LVS_AUTOARRANGE | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
        0, 0, rc.right, rc.bottom, hwndGroup, (HMENU)(UINT_PTR)IDC_GROUPLIST, g_hInst, NULL);

    if (hwndList == NULL)
        return NULL;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    A11y_SetName(hwndList, pszName);

    return hwndList;
}

static void DropIcons(PMGROUP *pg)
{
    if (pg->himlOwn != NULL)
        ImageList_Destroy(pg->himlOwn);
    pg->himlOwn = NULL;
}

/*
 * The room for the names stays what it is with pictures of the usual size.
 * They are in the font of the first screen, whichever screen this is, so
 * the metrics are that one's as well.
 */
static void SetSpacing(const PMGROUP *pg)
{
    HDC hdc = GetDC(pg->hwndList);
    HGDIOBJ hOld = SelectObject(hdc, (HFONT)SendMessageW(pg->hwndList, WM_GETFONT, 0, 0));
    int cyNames = GetSystemMetrics(SM_CYICONSPACING) - GetSystemMetrics(SM_CYICON);
    TEXTMETRICW tm;

    if (GetTextMetricsW(hdc, &tm))
        cyNames = max(cyNames, 2 * tm.tmHeight + NAME_GAP);
    SelectObject(hdc, hOld);
    ReleaseDC(pg->hwndList, hdc);

    ListView_SetIconSpacing(pg->hwndList,
        GetSystemMetrics(SM_CXICONSPACING) + max(0, pg->cxIcons - GetSystemMetrics(SM_CXICON)), pg->cxIcons + cyNames);
}

/* Gives the empty list its pictures. */
static void TakeIcons(PMGROUP *pg)
{
    BOOL fOwn;
    HIMAGELIST himl = ItemIcons_Open(pg->cItems, &fOwn);

    pg->cxIcons = ItemIcons_GetSize();
    ListView_SetImageList(pg->hwndList, himl, LVSIL_NORMAL);
    SetSpacing(pg);

    DropIcons(pg);
    if (fOwn)
        pg->himlOwn = himl;
}

static int GetIconIndex(const PMGROUP *pg, const PMITEM *pItem)
{
    int iIcon = pg->fResults ? ResultList_GetIcon(pItem) : -1;

    return iIcon >= 0 ? iIcon : ItemIcons_GetIndex(pg->himlOwn, pItem->pszPath);
}

/* FALSE if there is no memory for one more. */
static BOOL InsertLine(const PMGROUP *pg, UINT i)
{
    LVITEMW lvi;

    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.iItem = (int)i;
    lvi.iSubItem = 0;
    lvi.pszText = pg->pItems[i].pszName;
    lvi.iImage = GetIconIndex(pg, &pg->pItems[i]);
    return ListView_InsertItem(pg->hwndList, &lvi) >= 0;
}

/*
 * Makes the list and puts the items into it. This waits until the group
 * is first opened: a list and three hundred icons at start would be
 * work, and windows for a screen reader to take note of, spent on groups
 * that stay minimized.
 */
static void Populate(PMGROUP *pg)
{
    WCHAR szEmpty[256];
    UINT i;

    if (pg->fPopulated || pg->hwnd == NULL)
        return;

    if (pg->hwndList == NULL)
    {
        pg->hwndList = CreateList(pg->hwnd, pg);
        GroupColor_Apply(pg);
    }
    if (pg->hwndList == NULL)
        return;

    pg->fPopulated = TRUE;
    SendMessageW(pg->hwndList, WM_SETREDRAW, FALSE, 0);
    if (!pg->fResults)
        TakeIcons(pg);

    /* The place in the list is the item's number: one left out would shift the rest. */
    for (i = 0; i < pg->cItems && InsertLine(pg, i); i++)
        ;

    SendMessageW(pg->hwndList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(pg->hwndList, NULL, TRUE);
    if (pg->fResults)
        ResultList_Fit(pg->hwndList);
    A11y_SelectListItem(pg->hwndList, pg->iChosen);

    /* Else a screen reader says the name and falls silent. Nothing can be put among results. */
    if (pg->fSaysEmpty != (pg->cItems == 0))
    {
        pg->fSaysEmpty = (pg->cItems == 0);
        if (pg->fResults)
            Str_Copy(szEmpty, ARRAYSIZE(szEmpty), Str_Load(IDS_FINDNOMATCH));
        else
            wnsprintfW(szEmpty, ARRAYSIZE(szEmpty), L"%s %s", Str_Load(IDS_EMPTYGROUP), Str_Load(IDS_EMPTYHINT));
        A11y_SetDescription(pg->hwndList, pg->fSaysEmpty ? szEmpty : L"");
    }
}

/* ---- Messages ---- */

static BOOL OnCreate(HWND hwnd, const CREATESTRUCTW *pcs)
{
    const MDICREATESTRUCTW *pmcs = (const MDICREATESTRUCTW *)pcs->lpCreateParams;
    PMGROUP *pg = (PMGROUP *)pmcs->lParam;

    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)pg);

    pg->hwnd = hwnd;
    pg->hwndList = NULL;
    pg->fPopulated = FALSE;

    return TRUE;
}

static void OnSize(PMGROUP *pg, UINT nType, int cx, int cy)
{
    /* A group that starts minimized is first told a size as if it were open. */
    if (nType == SIZE_MINIMIZED || IsIconic(pg->hwnd))
    {
        /* The list is hidden with its window; do not leave the keyboard on it. */
        if (pg->hwndList != NULL && GetFocus() == pg->hwndList)
            SetFocus(g_hwndMDI);
        pg->fPassing = FALSE;
        Workspace_DescribeActive();
        Icons_UpdateSoon();
        return;
    }

    Populate(pg);
    if (pg->hwndList == NULL)
        return;

    MoveWindow(pg->hwndList, 0, 0, cx, cy, TRUE);
    if (pg->fResults)
        ResultList_Fit(pg->hwndList);

    /* The hint is in the middle, and the list itself knows of nothing there to paint again. */
    if (pg->cItems == 0)
        InvalidateRect(pg->hwndList, NULL, TRUE);

    /* Opened from its icon: the keyboard moves from the MDI client to the list. */
    if (GetFocus() == g_hwndMDI && Workspace_GetActive() == pg)
        GroupWnd_TakeFocus(pg);
    Workspace_DescribeActive();
    Icons_UpdateSoon();
}

void GroupWnd_GetMenuPoint(const PMGROUP *pg, POINT *ppt)
{
    int iItem = GroupWnd_GetSelection(pg);
    RECT rc;

    ppt->x = ppt->y = 0;
    if (IsIconic(pg->hwnd))
    {
        Icons_GetPoint(pg, ppt);
        return;
    }
    if (iItem >= 0 && ListView_GetItemRect(pg->hwndList, iItem, &rc, LVIR_ICON))
    {
        ppt->x = (rc.left + rc.right) / 2;
        ppt->y = (rc.top + rc.bottom) / 2;
    }
    ClientToScreen(pg->hwndList, ppt);
}

/* TRUE if there is no item there: between them, or in a group without any. */
static BOOL IsEmptySpot(const PMGROUP *pg, BOOL fKeyboard, POINT pt)
{
    LVHITTESTINFO ht;

    if (fKeyboard)
        return pg->cItems == 0;
    ZeroMemory(&ht, sizeof(ht));
    ht.pt = pt;
    ScreenToClient(pg->hwndList, &ht.pt);
    return ListView_HitTest(pg->hwndList, &ht) < 0;
}

void GroupWnd_ShowMenu(PMGROUP *pg, LPARAM lParam)
{
    BOOL fIcon = IsIconic(pg->hwnd);
    POINT pt;
    HMENU hMenu;

    pt.x = GET_X_LPARAM(lParam);
    pt.y = GET_Y_LPARAM(lParam);

    /* From the keyboard there is no mouse position. */
    if (lParam == -1)
        GroupWnd_GetMenuPoint(pg, &pt);

    /* As on the desktop of Explorer. */
    if (pg->fDesktop && !fIcon && IsEmptySpot(pg, lParam == -1, pt))
    {
        DeskMenu_Show(g_hwndFrame, pt);
        return;
    }

    hMenu = LoadMenuW(g_hInst, MAKEINTRESOURCEW(fIcon ? IDM_GROUPMENU : IDM_ITEMMENU));
    if (hMenu == NULL)
        return;

    /* In a workspace with a name the group is not deleted, it only goes out of there. */
    if (fIcon && Workspaces_Current() != WORKSPACE_DEFAULT)
        ModifyMenuW(hMenu, IDM_FILE_DELETE, MF_BYCOMMAND | MF_STRING, IDM_FILE_DELETE, Str_Load(IDS_TAKEOUT));

    if (pg->fDesktop)
    {
        AppendMenuW(GetSubMenu(hMenu, 0), MF_SEPARATOR, 0, NULL);
        AppendMenuW(GetSubMenu(hMenu, 0), MF_STRING, IDM_FILE_DESKMENU, Str_Load(IDS_DESKMENU));
    }

    /* The frame owns the menu, so its commands arrive where all commands do. */
    TrackPopupMenu(GetSubMenu(hMenu, 0), TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_hwndFrame, NULL);
    DestroyMenu(hMenu);
}

/*
 * As Windows 3.1 had it: the chosen item has its name in the colours of a
 * selection, and its picture stays as it is. A list view lays the colour
 * over the picture as well, so that one is drawn here.
 */
static LRESULT DrawItem(const PMGROUP *pg, const NMLVCUSTOMDRAW *pcd)
{
    HWND hwndList = pcd->nmcd.hdr.hwndFrom;
    int iItem = (int)pcd->nmcd.dwItemSpec;
    HDC hdc = pcd->nmcd.hdc;
    WCHAR szName[MAX_PATH];
    HFONT hFontOld;
    LVITEMW lvi;
    RECT rcIcon, rcText;
    HIMAGELIST himl;
    int cx, cy;

    if (pcd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (pcd->nmcd.dwDrawStage != CDDS_ITEMPREPAINT || ListView_GetItemState(hwndList, iItem, LVIS_SELECTED) == 0 ||
        !ListView_GetItemRect(hwndList, iItem, &rcIcon, LVIR_ICON) ||
        !ListView_GetItemRect(hwndList, iItem, &rcText, LVIR_LABEL))
        return CDRF_DODEFAULT;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.iItem = iItem;
    lvi.pszText = szName;
    lvi.cchTextMax = ARRAYSIZE(szName);
    if (!SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi))
        return CDRF_DODEFAULT;

    himl = ListView_GetImageList(hwndList, LVSIL_NORMAL);
    ImageList_GetIconSize(himl, &cx, &cy);
    ImageList_Draw(himl, lvi.iImage, hdc, (rcIcon.left + rcIcon.right - cx) / 2, (rcIcon.top + rcIcon.bottom - cy) / 2,
        ILD_TRANSPARENT);

    hFontOld = SelectObject(hdc, (HFONT)SendMessageW(hwndList, WM_GETFONT, 0, 0));
    FillRect(hdc, &rcText, GetSysColorBrush(COLOR_HIGHLIGHT));
    SetTextColor(hdc, GetSysColor(COLOR_HIGHLIGHTTEXT));
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, lvi.pszText, -1, &rcText, DT_CENTER | DT_NOPREFIX | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);

    /* The user's own colour may be the one of a selection. */
    if (GroupColor_IsOwn(pg))
    {
        GroupColor_Take(pg, hdc);
        FrameRect(hdc, &rcText, Colors_TakeBrush(hdc, GetTextColor(hdc)));
    }
    if (GetFocus() == hwndList && !(SendMessageW(hwndList, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
    {
        GroupColor_Take(pg, hdc);
        DrawFocusRect(hdc, &rcText);
    }
    SelectObject(hdc, hFontOld);
    return CDRF_SKIPDEFAULT;
}

/* One of the lines on an empty list; the next one comes below it. */
static void DrawLine(HDC hdc, UINT ids, RECT *prc)
{
    prc->top += DrawTextW(hdc, Str_Load(ids), -1, prc, DT_CENTER | DT_NOPREFIX | DT_WORDBREAK) + Dpi_Scale(EMPTY_GAP);
}

/* On the empty list; whoever cannot see it is told by its description. */
static LRESULT DrawEmpty(const PMGROUP *pg, const NMCUSTOMDRAW *pnmcd)
{
    int cx = Dpi_Metric(SM_CXICON);
    HGDIOBJ hFontOld;
    HICON hIcon;
    RECT rc;

    if (ListView_GetItemCount(pnmcd->hdr.hwndFrom) > 0)
        return pg->fResults ? ResultList_Draw((NMLVCUSTOMDRAW *)pnmcd, pg) : DrawItem(pg, (const NMLVCUSTOMDRAW *)pnmcd);
    if (pnmcd->dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYPOSTPAINT;

    if (pnmcd->dwDrawStage == CDDS_POSTPAINT)
    {
        GetClientRect(pnmcd->hdr.hwndFrom, &rc);
        rc.top += Dpi_Scale(EMPTY_TOP);
        hIcon = LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_PLUS), IMAGE_ICON, cx, cx, 0);
        if (hIcon != NULL)
        {
            DrawIconEx(pnmcd->hdc, (rc.left + rc.right - cx) / 2, rc.top, hIcon, cx, cx, 0, NULL, DI_NORMAL);
            DestroyIcon(hIcon);
            rc.top += cx + Dpi_Scale(EMPTY_GAP);
        }

        InflateRect(&rc, -Dpi_Scale(EMPTY_GAP), 0);
        hFontOld = SelectObject(pnmcd->hdc, (HFONT)SendMessageW(pnmcd->hdr.hwndFrom, WM_GETFONT, 0, 0));
        GroupColor_Take(pg, pnmcd->hdc);
        SetBkMode(pnmcd->hdc, TRANSPARENT);
        DrawLine(pnmcd->hdc, pg->fResults ? IDS_FINDNOMATCH : IDS_EMPTYGROUP, &rc);
        if (!pg->fResults)
            DrawLine(pnmcd->hdc, IDS_EMPTYHINT, &rc);
        SelectObject(pnmcd->hdc, hFontOld);
    }
    return CDRF_DODEFAULT;
}

static LRESULT OnNotify(const PMGROUP *pg, const NMHDR *pnmh)
{
    if (pg == NULL || pnmh->idFrom != IDC_GROUPLIST)
        return 0;

    switch (pnmh->code)
    {
    case LVN_ITEMACTIVATE:
        /* A double click. The Enter key is an accelerator and never gets here. */
        PostMessageW(g_hwndFrame, WM_COMMAND, GetKeyState(VK_SHIFT) < 0 ? IDM_FILE_OPENMIN : IDM_FILE_OPEN, 0);
        break;

    case NM_CLICK:
    case NM_RCLICK:
        /* Beside the items: Windows would leave the keyboard on nothing. */
        A11y_EnsureListSelection(pnmh->hwndFrom);
        break;

    case LVN_BEGINDRAG:
        Drag_Begin(GetParent(pnmh->hwndFrom), pnmh->hwndFrom, ((const NMLISTVIEW *)pnmh)->iItem);
        break;

    case LVN_KEYDOWN:
        if (((const NMLVKEYDOWN *)pnmh)->wVKey == VK_ESCAPE)
            Drag_Cancel();
        if (pg->fResults)
            ResultList_OnKey(pnmh->hwndFrom, ((const NMLVKEYDOWN *)pnmh)->wVKey);
        else
            A11y_StepWhereGridEnds(pnmh->hwndFrom, ((const NMLVKEYDOWN *)pnmh)->wVKey);
        break;

    case NM_CUSTOMDRAW:
        return DrawEmpty(pg, (const NMCUSTOMDRAW *)pnmh);
    }
    return 0;
}

static LRESULT CALLBACK GroupWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    PMGROUP *pg = (PMGROUP *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    RECT rc;

    switch (uMsg)
    {
    case WM_CREATE:
        if (!OnCreate(hwnd, (const CREATESTRUCTW *)lParam))
            return -1;
        break;

    case WM_SIZE:
        if (pg != NULL)
            OnSize(pg, (UINT)wParam, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        break;

    case WM_ERASEBKGND:
        if (pg == NULL)
            break;

        /* The list is over all of it, and a field of white under it would be seen on the way. */
        if (pg->hwndList == NULL)
        {
            GetClientRect(hwnd, &rc);
            FillRect((HDC)wParam, &rc, GroupColor_Take(pg, (HDC)wParam));
        }
        return TRUE;

    /* A minimized group is not seen itself: the row at the bottom has it, see icons.h. */
    case WM_WINDOWPOSCHANGING:
        if (IsIconic(hwnd))
            ((WINDOWPOS *)lParam)->flags = (((WINDOWPOS *)lParam)->flags & ~(UINT)SWP_SHOWWINDOW) | SWP_HIDEWINDOW;
        break;

    case WM_SYSCOMMAND:
        /* Restore, by a program or a screen reader. */
        if (pg != NULL && IsIconic(hwnd) && ((wParam & 0xFFF0) == SC_RESTORE || (wParam & 0xFFF0) == SC_MAXIMIZE))
            GroupOrder_CountVisit(pg);

        /* Ctrl+F6. The MDI client would go by the order the windows lie in. */
        if ((wParam & 0xFFF0) == SC_NEXTWINDOW || (wParam & 0xFFF0) == SC_PREVWINDOW)
        {
            Workspace_Step((wParam & 0xFFF0) == SC_PREVWINDOW);
            return 0;
        }
        break;

    case WM_SETFOCUS:
        DefMDIChildProcW(hwnd, uMsg, wParam, lParam);
        if (pg != NULL && !IsIconic(hwnd))
            GroupWnd_TakeFocus(pg);
        return 0;

    case WM_MDIACTIVATE:
        /* lParam is the window that becomes the current one. */
        if ((HWND)lParam == hwnd)
        {
            Workspace_DescribeActive();
            Icons_UpdateSoon();
        }
        break;

    case WM_NOTIFY:
        return OnNotify(pg, (const NMHDR *)lParam);

    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (Drag_OnMessage(hwnd, uMsg, lParam))
            return 0;
        break;

    case WM_DROPFILES:
        /* Not under an open box, which may be about these very items. */
        if (pg == NULL || !IsWindowEnabled(g_hwndFrame))
        {
            DragFinish((HDROP)wParam);
            return 0;
        }
        Frame_Hold(TRUE);
        PasteItems_Drop(g_hwndFrame, pg, (HDROP)wParam);
        Frame_Hold(FALSE);
        return 0;

    case WM_CONTEXTMENU:
        if (pg != NULL)
            GroupWnd_ShowMenu(pg, lParam);
        return 0;

    case WM_CLOSE:
        /* A group is never closed, only put away as an icon. Search results go. */
        if (pg != NULL && pg->fResults)
        {
            PostMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_FINDCLOSE, 0);
            return 0;
        }

        if (pg != NULL)
            Workspace_PutAway(pg);
        return 0;

    case WM_DESTROY:
        if (pg != NULL)
        {
            if (pg->hwndList != NULL)
            {
                A11y_ClearName(pg->hwndList);
                ListView_SetImageList(pg->hwndList, NULL, LVSIL_NORMAL);
            }
            DropIcons(pg);
            pg->hwnd = NULL;
            pg->hwndList = NULL;
            pg->fPopulated = FALSE;
            if (pg->hIcon != NULL)
                DestroyIcon(pg->hIcon);
            pg->hIcon = NULL;
            if (pg->hIconLarge != NULL)
                DestroyIcon(pg->hIconLarge);
            pg->hIconLarge = NULL;
        }
        break;
    }

    return DefMDIChildProcW(hwnd, uMsg, wParam, lParam);
}

/* ---- For the rest of the program ---- */

BOOL GroupWnd_Register(void)
{
    WNDCLASSEXW wc;

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = GroupWndProc;
    wc.hInstance = g_hInst;
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_GROUP));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = c_szGroupClass;

    return RegisterClassExW(&wc) != 0;
}

void GroupWnd_UpdateIcon(PMGROUP *pg)
{
    HICON hOld = pg->hIcon;

    if (pg->hwnd == NULL)
        return;

    pg->hIcon = GroupIcon_Load(pg, Dpi_Metric(SM_CXSMICON));
    SendMessageW(pg->hwnd, WM_SETICON, ICON_SMALL, (LPARAM)pg->hIcon);
    if (hOld != NULL)
        DestroyIcon(hOld);

    if (pg->hIconLarge != NULL)
        DestroyIcon(pg->hIconLarge);
    pg->hIconLarge = NULL;
    Icons_UpdateSoon();
}

HICON GroupWnd_GetLargeIcon(PMGROUP *pg)
{
    if (pg->hIconLarge == NULL && pg->hwnd != NULL)
        pg->hIconLarge = GroupIcon_Load(pg, Dpi_Metric(SM_CXICON));
    return pg->hIconLarge;
}

HWND GroupWnd_Create(PMGROUP *pg, BOOL fMinimized)
{
    MDICREATESTRUCTW mcs;
    HWND hwnd;

    ZeroMemory(&mcs, sizeof(mcs));
    mcs.szClass = c_szGroupClass;
    mcs.szTitle = pg->pszName;
    mcs.hOwner = g_hInst;
    mcs.x = mcs.y = mcs.cx = mcs.cy = CW_USEDEFAULT;
    if (pg->fHasPlace)
    {
        mcs.x = pg->rcPlace.left;
        mcs.y = pg->rcPlace.top;
        mcs.cx = pg->rcPlace.right - pg->rcPlace.left;
        mcs.cy = pg->rcPlace.bottom - pg->rcPlace.top;
    }
    mcs.style = fMinimized ? WS_MINIMIZE : 0;
    mcs.lParam = (LPARAM)pg;
    GroupColor_Read(pg);

    hwnd = (HWND)SendMessageW(g_hwndMDI, WM_MDICREATE, 0, (LPARAM)&mcs);

    /* Files of other programs, see pasteitems.h. */
    if (hwnd != NULL && !pg->fApps && !pg->fResults)
        DragAcceptFiles(hwnd, TRUE);

    /* Made so, it has not come by WM_WINDOWPOSCHANGING. */
    if (hwnd != NULL && IsIconic(hwnd))
        ShowWindow(hwnd, SW_HIDE);

    if (hwnd != NULL)
        GroupWnd_UpdateIcon(pg);
    return hwnd;
}

PMGROUP *GroupWnd_FromWindow(HWND hwnd)
{
    if ((WNDPROC)GetClassLongPtrW(hwnd, GCLP_WNDPROC) != GroupWndProc)
        return NULL;

    return (PMGROUP *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
}

int GroupWnd_GetState(const PMGROUP *pg)
{
    if (pg->hwnd == NULL || IsIconic(pg->hwnd))
        return GS_MINIMIZED;

    return IsZoomed(pg->hwnd) ? GS_MAXIMIZED : GS_NORMAL;
}

void GroupWnd_NotePlace(PMGROUP *pg)
{
    WINDOWPLACEMENT wp;

    /* One that has never been open is where Windows would put it anyway. */
    if (pg->hwnd == NULL || (IsIconic(pg->hwnd) && !pg->fPopulated && !pg->fHasPlace))
        return;

    wp.length = sizeof(wp);
    if (GetWindowPlacement(pg->hwnd, &wp) && !IsRectEmpty(&wp.rcNormalPosition))
    {
        pg->rcPlace = wp.rcNormalPosition;
        pg->fHasPlace = TRUE;
    }
}

int GroupWnd_GetSelection(const PMGROUP *pg)
{
    if (pg->hwnd == NULL || IsIconic(pg->hwnd) || !pg->fPopulated)
        return -1;

    return ListView_GetNextItem(pg->hwndList, -1, LVNI_SELECTED);
}

int GroupWnd_GetChosen(const PMGROUP *pg)
{
    if (pg->hwndList == NULL || !pg->fPopulated)
        return pg->iChosen;

    return max(0, ListView_GetNextItem(pg->hwndList, -1, LVNI_SELECTED));
}

void GroupWnd_Select(PMGROUP *pg, int iItem)
{
    if (pg->hwnd == NULL || IsIconic(pg->hwnd))
        return;

    Populate(pg);
    if (pg->hwndList != NULL)
        A11y_SelectListItem(pg->hwndList, iItem);
}

static void SetItem(HWND hwndList, int iItem, WCHAR *pszName, int iImage)
{
    LVITEMW lvi;

    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.iItem = iItem;
    lvi.iSubItem = 0;
    lvi.pszText = pszName;
    lvi.iImage = iImage;
    SendMessageW(hwndList, LVM_SETITEMW, 0, (LPARAM)&lvi);
}

static int GetImage(HWND hwndList, int iItem)
{
    LVITEMW lvi;

    lvi.mask = LVIF_IMAGE;
    lvi.iItem = iItem;
    lvi.iSubItem = 0;
    lvi.iImage = 0;
    SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi);
    return lvi.iImage;
}

void GroupWnd_SwapItems(PMGROUP *pg, int iFrom, int iTo)
{
    int iImageFrom, iImageTo;

    if (pg->hwndList == NULL || !pg->fPopulated)
        return;

    iImageFrom = GetImage(pg->hwndList, iFrom);
    iImageTo = GetImage(pg->hwndList, iTo);

    /* On to the new place first: of a new name under the keyboard a screen reader would read the wrong one. */
    A11y_SelectListItem(pg->hwndList, iTo);
    SetItem(pg->hwndList, iTo, pg->pItems[iTo].pszName, iImageFrom);
    SetItem(pg->hwndList, iFrom, pg->pItems[iFrom].pszName, iImageTo);
}

void GroupWnd_Refresh(PMGROUP *pg)
{
    GroupWnd_RefreshOn(pg, GroupWnd_GetChosen(pg));
}

void GroupWnd_RefreshOn(PMGROUP *pg, int iItem)
{
    pg->iChosen = iItem;
    if (pg->hwnd == NULL)
        return;

    if (pg->hwndList != NULL)
        ListView_DeleteAllItems(pg->hwndList);
    pg->fPopulated = FALSE;

    if (!IsIconic(pg->hwnd))
        Populate(pg);
}

void GroupWnd_UpdateLooks(void)
{
    HWND hwnd;

    for (hwnd = GetWindow(g_hwndMDI, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        PMGROUP *pg = GroupWnd_FromWindow(hwnd);

        if (pg == NULL || pg->hwndList == NULL)
            continue;

        GroupColor_Apply(pg);
        if (pg->fResults)
            continue;

        /* Put in anew: with only other pictures the list would lay them out by where they were, not in their order. */
        if (pg->cxIcons != ItemIcons_GetSize())
            GroupWnd_Refresh(pg);
    }
}

void GroupWnd_InsertItems(PMGROUP *pg, UINT iFirst, UINT cItems)
{
    UINT i;

    /* Else they come with all the others, when the list is filled. */
    if (pg->hwndList == NULL || !pg->fPopulated)
        return;

    for (i = iFirst; i < iFirst + cItems && InsertLine(pg, i); i++)
        ;

    if (pg->fResults)
        ResultList_Fit(pg->hwndList);
    ListView_EnsureVisible(pg->hwndList, GroupWnd_GetChosen(pg), FALSE);
}

/*
 * Behind another program PMShell leaves the keyboard alone. SetFocus would pull it to the front on the way, and Windows
 * then names it as the window in front only when all is done: NVDA has stopped listening by then. Whoever wants PMShell
 * in front brings it there, and the frame gives the keyboard to the current group as it comes.
 */
static BOOL IsBehind(void)
{
    return GetActiveWindow() == NULL;
}

void GroupWnd_TakeFocus(PMGROUP *pg)
{
    if (pg->hwnd == NULL)
        return;

    /* A minimized window cannot hold the keyboard; the MDI client does. */
    if (IsIconic(pg->hwnd))
    {
        if (!IsBehind())
            SetFocus(g_hwndMDI);
        return;
    }

    Populate(pg);
    if (pg->hwndList == NULL)
        return;

    A11y_EnsureListSelection(pg->hwndList);

    if (IsBehind() || GetFocus() == pg->hwndList)
        return;

    /*
     * A list tells of the keyboard twice, for itself and a moment later for
     * its item. A screen reader that wakes up at the first of the two reads
     * the item twice. So the group's window has the keyboard first, as when
     * Windows brings it to the front: what wakes up at that finds both.
     */
    if (GetFocus() != pg->hwnd)
    {
        SetFocus(pg->hwnd);     /* its WM_SETFOCUS comes back here */
        return;
    }

    Sleep(WAKE_MS);
    SetFocus(pg->hwndList);
}
