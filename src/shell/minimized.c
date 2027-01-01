/*
 * MINIMIZED.C
 *   The minimized windows along the bottom of the screen.
 *
 *   They are the lines of a real list, only with the icons side by side:
 *   so Windows itself tells a screen reader what is where, and all of a
 *   place belongs to its window, not only the picture and the name.
 *
 *   They fill one row. If there are more, a button at each end turns to
 *   those before and after. The keyboard goes through all of them, and the
 *   row follows.
 *
 *   It lies behind all other windows, but for while the keyboard is in it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "minimized.h"
#include "a11y.h"
#include "attention.h"
#include "desks.h"
#include "dpi.h"
#include "resource.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"
#include "volumebox.h"

#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL   0x020A
#endif

#define ITEMS_MAX       256
#define TASKS_MAX       256
#define NAME_LINES      2
#define GAP             3
#define CELL_CY_MAX     255         /* a list takes no higher line */
#define LOOK_MS         250         /* a window takes a moment to hide or to show itself */
#define ICON_MS         100
#define ICONS_MS        500         /* for all of them together */
#define IDT_LOOK        1
#define WM_OPENLINE     (WM_USER + 1)

typedef struct ITEM {
    HWND  hwnd;
    HICON hIcon;                    /* that window's own */
    WCHAR szName[100];
} ITEM;

static const WCHAR c_szClass[] = L"PMShellMinimized";

static HWND          s_hwnd;
static HWND          s_hwndList;
static HWND          s_hwndPrevious;
static HWND          s_hwndNext;
static HWND          s_hwndTip;
static int           s_iTip = -1;   /* whose whole name it has */
static WNDPROC       s_pfnList;
static HWINEVENTHOOK s_hHook;
static HFONT         s_hFont;
static ITEM          s_aItems[ITEMS_MAX];   /* as the lines of the list */
static int           s_cItems;
static int           s_cShown = 1;  /* so many fit in the row */
static SIZE          s_sizeItem;
static SIZE          s_sizeIcon;
static UINT          s_nDpi;        /* of the first screen, where it stands; the main window may be on another */
static int           s_cxTurn;      /* one of the buttons at the ends */
static int           s_nWheel;      /* of a turn of the wheel that is not whole yet */
static BOOL          s_fFront;      /* the keyboard is in it */
static BOOL          s_fOwed;       /* a name has changed meanwhile, and the lines do not have it yet */
static HWND          s_hwndBefore;  /* where the user was */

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

static int GetFirst(void)
{
    return (int)SendMessageW(s_hwndList, LB_GETTOPINDEX, 0, 0);
}

static int GetChosen(void)
{
    return (int)SendMessageW(s_hwndList, LB_GETCURSEL, 0, 0);
}

static void UpdateTurn(HWND hwndTurn, UINT idsNone, UINT idsMore, int cMore)
{
    WCHAR szText[64], szBefore[64];

    if (cMore > 0)
        wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(idsMore), (UINT)cMore);
    else
        Str_Copy(szText, ARRAYSIZE(szText), Str_Load(idsNone));

    GetWindowTextW(hwndTurn, szBefore, ARRAYSIZE(szBefore));
    if (lstrcmpW(szText, szBefore) != 0)
    {
        SetWindowTextW(hwndTurn, szText);
        InvalidateRect(hwndTurn, NULL, TRUE);
    }
    EnableWindow(hwndTurn, cMore > 0);
}

static int GetMoreBefore(void)
{
    return GetFirst();
}

static int GetMoreAfter(void)
{
    return max(0, s_cItems - GetFirst() - s_cShown);
}

static void UpdateTurns(void)
{
    UpdateTurn(s_hwndPrevious, IDS_TURNPREVIOUS, IDS_TURNPREVIOUSMORE, GetMoreBefore());
    UpdateTurn(s_hwndNext, IDS_TURNNEXT, IDS_TURNNEXTMORE, GetMoreAfter());
}

/* To the set before or after this one. */
static void Turn(int nSets)
{
    int iFirst = GetFirst() + nSets * s_cShown;

    SendMessageW(s_hwndList, LB_SETTOPINDEX, (WPARAM)max(0, min(iFirst, s_cItems - s_cShown)), 0);
    UpdateTurns();
}

static void NoteBefore(void)
{
    HWND hwnd = g_sysint.GetFront();

    if (!s_fFront && hwnd != s_hwnd)
        s_hwndBefore = hwnd;
}

/* The button: the user is then on the first of those that have come, and the button itself keeps nobody. */
static void OnTurn(int nSets)
{
    int iFirst = GetFirst();

    Turn(nSets);

    /* At the end fewer come than a whole set. */
    iFirst = nSets > 0 ? iFirst + s_cShown : GetFirst();
    SendMessageW(s_hwndList, LB_SETCURSEL, (WPARAM)min(iFirst, s_cItems - 1), 0);
    UpdateTurns();

    /* A screen reader presses it without a click, and then nothing has brought the strip to the front. */
    if (s_fFront)
        SetFocus(s_hwndList);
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
    BOOL fTurns;
    int cxTurn, cxList;

    if (s_cItems == 0)
    {
        if (s_fFront)
            GoBack();
        ShowWindow(s_hwnd, SW_HIDE);
        return;
    }

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    s_cShown = max(1, (rcWork.right - rcWork.left) / s_sizeItem.cx);
    fTurns = s_cItems > s_cShown;
    if (fTurns)
        s_cShown = max(1, (rcWork.right - rcWork.left - 2 * s_cxTurn) / s_sizeItem.cx);
    else
        s_cShown = s_cItems;
    cxTurn = fTurns ? s_cxTurn : 0;
    cxList = s_cShown * s_sizeItem.cx;

    MoveWindow(s_hwndPrevious, 0, 0, cxTurn, s_sizeItem.cy, TRUE);
    MoveWindow(s_hwndList, cxTurn, 0, cxList, s_sizeItem.cy, TRUE);
    MoveWindow(s_hwndNext, cxTurn + cxList, 0, cxTurn, s_sizeItem.cy, TRUE);
    ShowWindow(s_hwndPrevious, fTurns ? SW_SHOWNA : SW_HIDE);
    ShowWindow(s_hwndNext, fTurns ? SW_SHOWNA : SW_HIDE);

    SetWindowPos(s_hwnd, s_fFront ? HWND_TOP : HWND_BOTTOM, rcWork.left, rcWork.bottom - s_sizeItem.cy,
        cxList + 2 * cxTurn, s_sizeItem.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    /* No room is left empty behind the last one. */
    if (GetFirst() > s_cItems - s_cShown)
        SendMessageW(s_hwndList, LB_SETTOPINDEX, (WPARAM)(s_cItems - s_cShown), 0);
    UpdateTurns();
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

/* The lines as a screen reader has them, with the place: in a list like this it is not told by itself. */
static void Fill(int iChosen)
{
    int iFirst = GetFirst();
    WCHAR szLine[160];
    int i;

    s_iTip = -1;
    SendMessageW(s_hwndList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(s_hwndList, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < s_cItems; i++)
    {
        wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_MINIMIZEDITEM), s_aItems[i].szName, (UINT)(i + 1),
            (UINT)s_cItems);
        SendMessageW(s_hwndList, LB_ADDSTRING, 0, (LPARAM)szLine);
    }
    SendMessageW(s_hwndList, LB_SETTOPINDEX, (WPARAM)iFirst, 0);
    if (s_cItems > 0)
        SendMessageW(s_hwndList, LB_SETCURSEL, (WPARAM)max(0, min(iChosen, s_cItems - 1)), 0);
    SendMessageW(s_hwndList, WM_SETREDRAW, TRUE, 0);
}

/* They keep their places: one that is gone leaves, and a new one comes last. */
static void Look(void)
{
    HWND ahwnd[TASKS_MAX];
    WCHAR szName[ARRAYSIZE(s_aItems[0].szName)];
    int cTasks = (int)Tasks_List(ahwnd, ARRAYSIZE(ahwnd));
    int iChosen = GetChosen();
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
        Fill(iNewChosen);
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

/* ---- Painting ---- */

static HGDIOBJ SelectNameFont(HDC hdc)
{
    return SelectObject(hdc, s_hFont != NULL ? (HGDIOBJ)s_hFont : GetStockObject(DEFAULT_GUI_FONT));
}

/* What the sizes and the colours of Windows are now. */
static void TakeMetrics(void)
{
    WCHAR szMore[32];
    LOGFONTW lf;
    HGDIOBJ hOld;
    TEXTMETRICW tm;
    SIZE sizeMore;
    HDC hdc;

    if (s_hFont != NULL)
        DeleteObject(s_hFont);
    s_hFont = NULL;
    if (SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof(lf), &lf, 0))
    {
        lf.lfHeight = Dpi_ScaleTo(lf.lfHeight, s_nDpi);
        s_hFont = CreateFontIndirectW(&lf);
    }

    wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_MINIMIZEDMORE), (UINT)ITEMS_MAX);
    hdc = GetDC(s_hwnd);
    hOld = SelectNameFont(hdc);
    GetTextMetricsW(hdc, &tm);
    GetTextExtentPoint32W(hdc, szMore, lstrlenW(szMore), &sizeMore);
    SelectObject(hdc, hOld);
    ReleaseDC(s_hwnd, hdc);

    s_sizeIcon.cx = Dpi_ScaleTo(GetSystemMetrics(SM_CXICON), s_nDpi);
    s_sizeIcon.cy = Dpi_ScaleTo(GetSystemMetrics(SM_CYICON), s_nDpi);
    s_sizeItem.cx = max(Dpi_ScaleTo(GetSystemMetrics(SM_CXICONSPACING), s_nDpi), s_sizeIcon.cx + 2 * GAP);
    s_sizeItem.cy = min(s_sizeIcon.cy + NAME_LINES * tm.tmHeight + 4 * GAP, CELL_CY_MAX);
    s_cxTurn = sizeMore.cx + 4 * GAP;

    SendMessageW(s_hwndList, LB_SETCOLUMNWIDTH, (WPARAM)s_sizeItem.cx, 0);
    SendMessageW(s_hwndList, LB_SETITEMHEIGHT, 0, s_sizeItem.cy);
}

/* The screen as it is behind it, with its picture if it has one. */
static void PaintBehind(HDC hdc, const RECT *prc)
{
    int nSaved = SaveDC(hdc);

    FillRect(hdc, prc, GetSysColorBrush(COLOR_BACKGROUND));
    IntersectClipRect(hdc, prc->left, prc->top, prc->right, prc->bottom);
    PaintDesktop(hdc);
    RestoreDC(hdc, nSaved);
}

static void PaintItem(const DRAWITEMSTRUCT *pdis)
{
    const ITEM *pItem = &s_aItems[pdis->itemID];
    const RECT *prcItem = &pdis->rcItem;
    BOOL fChosen = (pdis->itemState & ODS_FOCUS) != 0;
    int cxIcon = s_sizeIcon.cx;
    int cyIcon = s_sizeIcon.cy;
    UINT uFormat = DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS | DT_NOPREFIX;
    HGDIOBJ hOld = SelectNameFont(pdis->hDC);
    RECT rcName, rcRoom;
    int cxName, cyName;

    PaintBehind(pdis->hDC, prcItem);
    DrawIconEx(pdis->hDC, (prcItem->left + prcItem->right - cxIcon) / 2, prcItem->top + GAP, pItem->hIcon, cxIcon,
        cyIcon, 0, NULL, DI_NORMAL);

    rcRoom = *prcItem;
    InflateRect(&rcRoom, -GAP, 0);
    rcRoom.top += cyIcon + 2 * GAP;
    rcRoom.bottom -= GAP;

    /* The name is on a field of its own, only as large as it is. */
    rcName = rcRoom;
    DrawTextW(pdis->hDC, pItem->szName, -1, &rcName, uFormat | DT_CALCRECT);
    cxName = min(rcName.right - rcName.left + 2 * GAP, rcRoom.right - rcRoom.left);
    cyName = min(rcName.bottom - rcName.top, rcRoom.bottom - rcRoom.top);
    rcName.left = (rcRoom.left + rcRoom.right - cxName) / 2;
    rcName.right = rcName.left + cxName;
    rcName.top = rcRoom.top;
    rcName.bottom = rcName.top + cyName;

    FillRect(pdis->hDC, &rcName, GetSysColorBrush(fChosen ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    SetBkMode(pdis->hDC, TRANSPARENT);
    SetTextColor(pdis->hDC, GetSysColor(fChosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextW(pdis->hDC, pItem->szName, -1, &rcName, uFormat);
    if (fChosen)
        DrawFocusRect(pdis->hDC, prcItem);
    SelectObject(pdis->hDC, hOld);
}

/* A triangle that points to the left or the right, as large as the icons beside it call for. */
static void PaintArrow(HDC hdc, int x, int y, int cy, BOOL fLeft, int nColor)
{
    HGDIOBJ hOldBrush = SelectObject(hdc, GetSysColorBrush(nColor));
    HGDIOBJ hOldPen = SelectObject(hdc, GetStockObject(NULL_PEN));
    int cx = cy / 2;
    POINT apt[3];

    apt[0].x = apt[1].x = fLeft ? x + cx / 2 : x - cx / 2;
    apt[2].x = fLeft ? x - cx / 2 : x + cx / 2;
    apt[0].y = y - cy / 2;
    apt[1].y = y + cy / 2;
    apt[2].y = y;
    Polygon(hdc, apt, ARRAYSIZE(apt));
    SelectObject(hdc, hOldPen);
    SelectObject(hdc, hOldBrush);
}

/* An arrow, and below it how many are there. */
static void PaintTurn(const DRAWITEMSTRUCT *pdis)
{
    BOOL fBack = pdis->hwndItem == s_hwndPrevious;
    int cMore = fBack ? GetMoreBefore() : GetMoreAfter();
    HGDIOBJ hOld = SelectNameFont(pdis->hDC);
    RECT rc = pdis->rcItem;
    WCHAR szMore[32];

    DrawFrameControl(pdis->hDC, &rc, DFC_BUTTON, DFCS_BUTTONPUSH | (pdis->itemState & ODS_SELECTED ? DFCS_PUSHED : 0));

    PaintArrow(pdis->hDC, rc.right / 2, GAP + s_sizeIcon.cy / 2, s_sizeIcon.cy * 3 / 4, fBack,
        pdis->itemState & ODS_DISABLED ? COLOR_BTNSHADOW : COLOR_BTNTEXT);

    if (cMore > 0)
    {
        rc.top = s_sizeIcon.cy + 2 * GAP;
        wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_MINIMIZEDMORE), (UINT)cMore);
        SetBkMode(pdis->hDC, TRANSPARENT);
        SetTextColor(pdis->hDC, GetSysColor(COLOR_BTNTEXT));
        DrawTextW(pdis->hDC, szMore, -1, &rc, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    SelectObject(pdis->hDC, hOld);
}

/* ---- The keys, the mouse and the window ---- */

static void Open(int i)
{
    if (i >= 0 && i < s_cItems)
        Desks_SwitchTo(s_aItems[i].hwnd);
}

static void OnWheel(int nDelta)
{
    s_nWheel += nDelta;
    if (s_nWheel < WHEEL_DELTA && s_nWheel > -WHEEL_DELTA)
        return;

    Turn(s_nWheel > 0 ? -1 : 1);
    s_nWheel = 0;
}

/* The whole name for the mouse: below the icon there is room for two lines. */
static void UpdateTip(HWND hwndList, LPARAM lParam)
{
    DWORD dwAt = (DWORD)SendMessageW(hwndList, LB_ITEMFROMPOINT, 0, lParam);
    int iAt = HIWORD(dwAt) == 0 && LOWORD(dwAt) < s_cItems ? (int)LOWORD(dwAt) : -1;
    TOOLINFOW ti;

    if (iAt == s_iTip || s_hwndTip == NULL)
        return;
    s_iTip = iAt;

    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = s_hwnd;
    ti.uId = (UINT_PTR)hwndList;
    ti.lpszText = iAt >= 0 ? s_aItems[iAt].szName : L"";
    SendMessageW(s_hwndTip, TTM_POP, 0, 0);
    SendMessageW(s_hwndTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
}

static void MakeTip(void)
{
    TOOLINFOW ti;

    s_hwndTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
        0, 0, 0, 0, s_hwnd, NULL, g_hInst, NULL);
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = s_hwnd;
    ti.uId = (UINT_PTR)s_hwndList;
    ti.lpszText = L"";
    SendMessageW(s_hwndTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

static LRESULT CALLBACK ListProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_KEYDOWN:
        if (wParam == VK_RETURN)
        {
            Open(GetChosen());
            return 0;
        }
        if (wParam == VK_ESCAPE)
        {
            GoBack();
            return 0;
        }
        /* There is nowhere else to go: the buttons at the ends are for the mouse, and the arrow keys do without. */
        if (wParam == VK_TAB)
            wParam = GetKeyState(VK_SHIFT) < 0 ? VK_LEFT : VK_RIGHT;
        break;

    case WM_MOUSEMOVE:
        UpdateTip(hwnd, lParam);
        break;

    case WM_MOUSEWHEEL:
        OnWheel(GET_WHEEL_DELTA_WPARAM(wParam));
        return 0;
    }

    return CallWindowProcW(s_pfnList, hwnd, uMsg, wParam, lParam);
}

static void OnActivate(BOOL fActive)
{
    s_fFront = fActive;
    SetWindowPos(s_hwnd, fActive ? HWND_TOP : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (fActive)
        SetFocus(s_hwndList);
    else if (s_fOwed)
        Minimized_LookSoon();
}

static void OnCommand(WORD id, WORD nCode)
{
    switch (id)
    {
    case IDC_MINIMIZED:
        if (nCode == LBN_DBLCLK)
            Open(GetChosen());
        else if (nCode == LBN_SELCHANGE)
            UpdateTurns();
        break;

    case IDC_MINIMIZEDPREVIOUS:
        if (nCode == BN_CLICKED)
            OnTurn(-1);
        break;

    case IDC_MINIMIZEDNEXT:
        if (nCode == BN_CLICKED)
            OnTurn(1);
        break;
    }
}

static LRESULT CALLBACK MinimizedWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_TIMER:
        KillTimer(hwnd, IDT_LOOK);
        Look();
        return 0;

    case WM_OPENLINE:
        Open((int)wParam);
        return 0;

    case WM_COMMAND:
        OnCommand(LOWORD(wParam), HIWORD(wParam));
        return 0;

    case WM_DRAWITEM:
        {
            const DRAWITEMSTRUCT *pdis = (const DRAWITEMSTRUCT *)lParam;

            if (pdis->CtlType == ODT_BUTTON)
                PaintTurn(pdis);
            else if (pdis->itemID < (UINT)s_cItems)
                PaintItem(pdis);
        }
        return TRUE;

    case WM_CTLCOLORLISTBOX:
        return (LRESULT)GetSysColorBrush(COLOR_BACKGROUND);

    case WM_MOUSEACTIVATE:
        NoteBefore();
        return MA_ACTIVATE;

    case WM_ACTIVATE:
        OnActivate(LOWORD(wParam) != WA_INACTIVE);
        return 0;

    case WM_SETFOCUS:
        SetFocus(s_hwndList);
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
        if (uMsg == WM_DPICHANGED)
            s_nDpi = LOWORD(wParam);
        if (s_hwndList != NULL)
        {
            TakeMetrics();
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
        SendMessageW(s_hwndList, LB_SETCURSEL, (WPARAM)((GetChosen() + 1) % max(1, s_cItems)), 0);
        UpdateTurns();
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
    SetFocus(s_hwndList);
}

static HWND MakeTurn(UINT id)
{
    return CreateWindowExW(0, L"BUTTON", NULL, WS_CHILD | BS_OWNERDRAW, 0, 0, 0, 0, s_hwnd, (HMENU)(UINT_PTR)id,
        g_hInst, NULL);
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

    s_hwndPrevious = MakeTurn(IDC_MINIMIZEDPREVIOUS);
    s_hwndList = CreateWindowExW(0, L"LISTBOX", NULL, WS_CHILD | WS_VISIBLE | LBS_NOTIFY | LBS_MULTICOLUMN |
        LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT, 0, 0, 0, 0, s_hwnd, (HMENU)IDC_MINIMIZED,
        g_hInst, NULL);
    s_hwndNext = MakeTurn(IDC_MINIMIZEDNEXT);
    s_pfnList = (WNDPROC)SetWindowLongPtrW(s_hwndList, GWLP_WNDPROC, (LONG_PTR)ListProc);
    A11y_SetLineAction(s_hwndList, WM_OPENLINE);
    MakeTip();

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
    s_hwndList = NULL;
    s_hwndTip = NULL;       /* it goes with the window it belongs to */
    s_iTip = -1;
    s_cItems = 0;
    s_fOwed = FALSE;
    s_fFront = FALSE;
    s_hwndBefore = NULL;

    if (s_hFont != NULL)
        DeleteObject(s_hFont);
    s_hFont = NULL;
}
