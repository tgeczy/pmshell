/*
 * ICONROW.C
 *   A row of icons with their names, which is a real list.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "iconrow.h"
#include "a11y.h"
#include "dpi.h"
#include "resource.h"
#include "util.h"

#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL   0x020A
#endif

#define NAME_LINES      2
#define GAP             3
#define CELL_CY_MAX     255         /* a list takes no higher line */
#define NAME_MAX        MAX_PATH
#define MORE_WIDEST     999
#define WM_OPENLINE     (WM_USER + 1)

static WNDPROC s_pfnList;
static WNDPROC s_pfnButton;

/* ---- Where it stands ---- */

static int GetFirst(const ICONROW *pRow)
{
    return (int)SendMessageW(pRow->hwndList, LB_GETTOPINDEX, 0, 0);
}

int IconRow_GetChosen(const ICONROW *pRow)
{
    return (int)SendMessageW(pRow->hwndList, LB_GETCURSEL, 0, 0);
}

static int GetMoreBefore(const ICONROW *pRow)
{
    return GetFirst(pRow);
}

static int GetMoreAfter(const ICONROW *pRow)
{
    return max(0, pRow->cItems - GetFirst(pRow) - pRow->cShown);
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

static void UpdateTurns(const ICONROW *pRow)
{
    UpdateTurn(pRow->hwndPrevious, IDS_TURNPREVIOUS, IDS_TURNPREVIOUSMORE, GetMoreBefore(pRow));
    UpdateTurn(pRow->hwndNext, IDS_TURNNEXT, IDS_TURNNEXTMORE, GetMoreAfter(pRow));
}

/* To the set before or after this one. */
static void Turn(const ICONROW *pRow, int nSets)
{
    int iFirst = GetFirst(pRow) + nSets * pRow->cShown;

    SendMessageW(pRow->hwndList, LB_SETTOPINDEX, (WPARAM)max(0, min(iFirst, pRow->cItems - pRow->cShown)), 0);
    UpdateTurns(pRow);
}

/* The button. With the keyboard in the row the user is then on the first of those that have come. */
static void OnTurn(ICONROW *pRow, int nSets)
{
    int iFirst = GetFirst(pRow);

    Turn(pRow, nSets);
    if (!pRow->pOwner->fKeys)
        return;

    /* At the end fewer come than a whole set. */
    iFirst = min(nSets > 0 ? iFirst + pRow->cShown : GetFirst(pRow), pRow->cItems - 1);
    IconRow_Choose(pRow, iFirst);
    if (pRow->pOwner->pfnTurned != NULL)
        pRow->pOwner->pfnTurned();
}

static void OnWheel(ICONROW *pRow, int nDelta)
{
    pRow->nWheel += nDelta;
    if (pRow->nWheel < WHEEL_DELTA && pRow->nWheel > -WHEEL_DELTA)
        return;

    Turn(pRow, pRow->nWheel > 0 ? -1 : 1);
    pRow->nWheel = 0;
}

void IconRow_Choose(ICONROW *pRow, int i)
{
    if (i == IconRow_GetChosen(pRow))
        return;
    SendMessageW(pRow->hwndList, LB_SETCURSEL, (WPARAM)i, 0);
    UpdateTurns(pRow);
}

static int FromClient(const ICONROW *pRow, int x, int y)
{
    DWORD dwAt = (DWORD)SendMessageW(pRow->hwndList, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y));

    return HIWORD(dwAt) == 0 && LOWORD(dwAt) < pRow->cItems ? (int)LOWORD(dwAt) : -1;
}

int IconRow_FromPoint(const ICONROW *pRow, POINT pt)
{
    if (pRow->hwndList == NULL || WindowFromPoint(pt) != pRow->hwndList)
        return -1;

    ScreenToClient(pRow->hwndList, &pt);
    return FromClient(pRow, pt.x, pt.y);
}

/* ---- Filling and placing ---- */

/* With the place: in a list like this a screen reader is not told it by itself. */
static void MakeLine(const ICONROW *pRow, int i, int cItems, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[NAME_MAX];

    pRow->pOwner->pfnGetName(i, szName, ARRAYSIZE(szName));
    wnsprintfW(pszOut, (int)cchOut, Str_Load(pRow->pOwner->idsLine), szName, (UINT)(i + 1), (UINT)cItems);
}

static BOOL IsFilledSo(const ICONROW *pRow, int cItems)
{
    WCHAR szLine[NAME_MAX + 64], szBefore[NAME_MAX + 64];
    LRESULT cch;
    int i;

    if (cItems != pRow->cItems)
        return FALSE;

    for (i = 0; i < cItems; i++)
    {
        MakeLine(pRow, i, cItems, szLine, ARRAYSIZE(szLine));
        cch = SendMessageW(pRow->hwndList, LB_GETTEXTLEN, (WPARAM)i, 0);
        if (cch < 0 || cch >= (LRESULT)ARRAYSIZE(szBefore))
            return FALSE;
        SendMessageW(pRow->hwndList, LB_GETTEXT, (WPARAM)i, (LPARAM)szBefore);
        if (lstrcmpW(szLine, szBefore) != 0)
            return FALSE;
    }
    return TRUE;
}

void IconRow_Fill(ICONROW *pRow, int cItems, int iChosen)
{
    int iFirst = GetFirst(pRow);
    WCHAR szLine[NAME_MAX + 64];
    int i;

    pRow->iTip = -1;
    if (IsFilledSo(pRow, cItems))
    {
        InvalidateRect(pRow->hwndList, NULL, FALSE);
        IconRow_Choose(pRow, iChosen);
        return;
    }

    SendMessageW(pRow->hwndList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(pRow->hwndList, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < cItems; i++)
    {
        MakeLine(pRow, i, cItems, szLine, ARRAYSIZE(szLine));
        SendMessageW(pRow->hwndList, LB_ADDSTRING, 0, (LPARAM)szLine);
    }
    pRow->cItems = cItems;
    SendMessageW(pRow->hwndList, LB_SETTOPINDEX, (WPARAM)iFirst, 0);
    if (iChosen >= 0)
        SendMessageW(pRow->hwndList, LB_SETCURSEL, (WPARAM)iChosen, 0);
    SendMessageW(pRow->hwndList, WM_SETREDRAW, TRUE, 0);
}

int IconRow_Place(ICONROW *pRow, int cxRoom)
{
    BOOL fTurns;
    int cxTurn, cxList;

    pRow->cShown = max(1, cxRoom / pRow->sizeItem.cx);
    fTurns = pRow->cItems > pRow->cShown;
    if (fTurns)
        pRow->cShown = max(1, (cxRoom - 2 * pRow->cxTurn) / pRow->sizeItem.cx);
    else
        pRow->cShown = pRow->cItems;
    cxTurn = fTurns ? pRow->cxTurn : 0;
    cxList = pRow->cShown * pRow->sizeItem.cx;

    MoveWindow(pRow->hwndPrevious, 0, 0, cxTurn, pRow->sizeItem.cy, TRUE);
    MoveWindow(pRow->hwndList, cxTurn, 0, cxList, pRow->sizeItem.cy, TRUE);
    MoveWindow(pRow->hwndNext, cxTurn + cxList, 0, cxTurn, pRow->sizeItem.cy, TRUE);
    ShowWindow(pRow->hwndPrevious, fTurns ? SW_SHOWNA : SW_HIDE);
    ShowWindow(pRow->hwndNext, fTurns ? SW_SHOWNA : SW_HIDE);

    /* No room is left empty behind the last one. */
    if (GetFirst(pRow) > pRow->cItems - pRow->cShown)
        SendMessageW(pRow->hwndList, LB_SETTOPINDEX, (WPARAM)(pRow->cItems - pRow->cShown), 0);
    UpdateTurns(pRow);
    return cxList + 2 * cxTurn;
}

/* ---- Painting ---- */

static HGDIOBJ SelectNameFont(const ICONROW *pRow, HDC hdc)
{
    return SelectObject(hdc, pRow->hFont != NULL ? (HGDIOBJ)pRow->hFont : GetStockObject(DEFAULT_GUI_FONT));
}

void IconRow_TakeMetrics(ICONROW *pRow, UINT nDpi)
{
    WCHAR szMore[32];
    LOGFONTW lf;
    HGDIOBJ hOld;
    TEXTMETRICW tm;
    SIZE sizeMore;
    HDC hdc;

    if (pRow->hFont != NULL)
        DeleteObject(pRow->hFont);
    pRow->hFont = NULL;
    if (SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof(lf), &lf, 0))
    {
        lf.lfHeight = Dpi_ScaleTo(lf.lfHeight, nDpi);
        pRow->hFont = CreateFontIndirectW(&lf);
    }

    wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_MINIMIZEDMORE), (UINT)MORE_WIDEST);
    hdc = GetDC(pRow->hwnd);
    hOld = SelectNameFont(pRow, hdc);
    GetTextMetricsW(hdc, &tm);
    GetTextExtentPoint32W(hdc, szMore, lstrlenW(szMore), &sizeMore);
    SelectObject(hdc, hOld);
    ReleaseDC(pRow->hwnd, hdc);

    pRow->sizeIcon.cx = Dpi_ScaleTo(GetSystemMetrics(SM_CXICON), nDpi);
    pRow->sizeIcon.cy = Dpi_ScaleTo(GetSystemMetrics(SM_CYICON), nDpi);
    pRow->sizeItem.cx = max(Dpi_ScaleTo(GetSystemMetrics(SM_CXICONSPACING), nDpi), pRow->sizeIcon.cx + 2 * GAP);
    pRow->sizeItem.cy = min(pRow->sizeIcon.cy + NAME_LINES * tm.tmHeight + 4 * GAP, CELL_CY_MAX);
    pRow->cxTurn = sizeMore.cx + 4 * GAP;

    SendMessageW(pRow->hwndList, LB_SETCOLUMNWIDTH, (WPARAM)pRow->sizeItem.cx, 0);
    SendMessageW(pRow->hwndList, LB_SETITEMHEIGHT, 0, pRow->sizeItem.cy);
}

static HBRUSH GetBackBrush(const ICONROW *pRow, HDC hdc)
{
    return pRow->pOwner->pfnGetBrush != NULL ? pRow->pOwner->pfnGetBrush(hdc) : GetSysColorBrush(pRow->pOwner->nBackColor);
}

static void PaintBehind(const ICONROW *pRow, HDC hdc, const RECT *prc)
{
    int nSaved = SaveDC(hdc);

    FillRect(hdc, prc, GetBackBrush(pRow, hdc));
    IntersectClipRect(hdc, prc->left, prc->top, prc->right, prc->bottom);
    if (pRow->pOwner->fDesktop)
        PaintDesktop(hdc);
    RestoreDC(hdc, nSaved);
}

static void PaintItem(const ICONROW *pRow, const DRAWITEMSTRUCT *pdis)
{
    const RECT *prcItem = &pdis->rcItem;
    BOOL fChosen = (pdis->itemState & (pRow->pOwner->fKeys ? ODS_FOCUS : ODS_SELECTED)) != 0;
    int cxIcon = pRow->sizeIcon.cx;
    int cyIcon = pRow->sizeIcon.cy;
    UINT uFormat = DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS | DT_NOPREFIX;
    HGDIOBJ hOld = SelectNameFont(pRow, pdis->hDC);
    WCHAR szName[NAME_MAX];
    RECT rcName, rcRoom;
    HICON hIcon = pRow->pOwner->pfnGetIcon((int)pdis->itemID);
    int cxName, cyName;

    PaintBehind(pRow, pdis->hDC, prcItem);
    if (hIcon != NULL)
        DrawIconEx(pdis->hDC, (prcItem->left + prcItem->right - cxIcon) / 2, prcItem->top + GAP, hIcon, cxIcon,
            cyIcon, 0, NULL, DI_NORMAL);

    rcRoom = *prcItem;
    InflateRect(&rcRoom, -GAP, 0);
    rcRoom.top += cyIcon + 2 * GAP;
    rcRoom.bottom -= GAP;

    /* The name is on a field of its own, only as large as it is. */
    pRow->pOwner->pfnGetName((int)pdis->itemID, szName, ARRAYSIZE(szName));
    rcName = rcRoom;
    DrawTextW(pdis->hDC, szName, -1, &rcName, uFormat | DT_CALCRECT);
    cxName = min(rcName.right - rcName.left + 2 * GAP, rcRoom.right - rcRoom.left);
    cyName = min(rcName.bottom - rcName.top, rcRoom.bottom - rcRoom.top);
    rcName.left = (rcRoom.left + rcRoom.right - cxName) / 2;
    rcName.right = rcName.left + cxName;
    rcName.top = rcRoom.top;
    rcName.bottom = rcName.top + cyName;

    FillRect(pdis->hDC, &rcName, GetSysColorBrush(fChosen ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    SetBkMode(pdis->hDC, TRANSPARENT);
    SetTextColor(pdis->hDC, GetSysColor(fChosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    DrawTextW(pdis->hDC, szName, -1, &rcName, uFormat);
    if (fChosen && pRow->pOwner->fKeys)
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
static void PaintTurn(const ICONROW *pRow, const DRAWITEMSTRUCT *pdis)
{
    BOOL fBack = pdis->hwndItem == pRow->hwndPrevious;
    int cMore = fBack ? GetMoreBefore(pRow) : GetMoreAfter(pRow);
    HGDIOBJ hOld = SelectNameFont(pRow, pdis->hDC);
    RECT rc = pdis->rcItem;
    WCHAR szMore[32];

    DrawFrameControl(pdis->hDC, &rc, DFC_BUTTON, DFCS_BUTTONPUSH | (pdis->itemState & ODS_SELECTED ? DFCS_PUSHED : 0));

    PaintArrow(pdis->hDC, rc.right / 2, GAP + pRow->sizeIcon.cy / 2, pRow->sizeIcon.cy * 3 / 4, fBack,
        pdis->itemState & ODS_DISABLED ? COLOR_BTNSHADOW : COLOR_BTNTEXT);

    if (cMore > 0)
    {
        rc.top = pRow->sizeIcon.cy + 2 * GAP;
        wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_MINIMIZEDMORE), (UINT)cMore);
        SetBkMode(pdis->hDC, TRANSPARENT);
        SetTextColor(pdis->hDC, GetSysColor(COLOR_BTNTEXT));
        DrawTextW(pdis->hDC, szMore, -1, &rc, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    SelectObject(pdis->hDC, hOld);
}

/* ---- The whole name for the mouse: below the icon there is room for two lines ---- */

static void FillToolInfo(const ICONROW *pRow, TOOLINFOW *pti, WCHAR *pszText)
{
    ZeroMemory(pti, sizeof(*pti));
    pti->cbSize = TTTOOLINFOW_V1_SIZE;
    pti->uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    pti->hwnd = pRow->hwnd;
    pti->uId = (UINT_PTR)pRow->hwndList;
    pti->lpszText = pszText;
}

static void MakeTip(ICONROW *pRow)
{
    TOOLINFOW ti;

    pRow->hwndTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
        0, 0, 0, 0, pRow->hwnd, NULL, g_hInst, NULL);
    FillToolInfo(pRow, &ti, L"");
    SendMessageW(pRow->hwndTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

static void UpdateTip(ICONROW *pRow, int iAt)
{
    WCHAR szName[NAME_MAX] = L"";
    TOOLINFOW ti;

    if (iAt == pRow->iTip || pRow->hwndTip == NULL)
        return;
    pRow->iTip = iAt;

    if (iAt >= 0)
        pRow->pOwner->pfnGetName(iAt, szName, ARRAYSIZE(szName));
    FillToolInfo(pRow, &ti, szName);
    SendMessageW(pRow->hwndTip, TTM_POP, 0, 0);
    SendMessageW(pRow->hwndTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
}

/* ---- Messages ---- */

static ICONROW *FromControl(HWND hwnd)
{
    return (ICONROW *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
}

static LRESULT CALLBACK ListProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ICONROW *pRow = FromControl(hwnd);
    int iAt;

    if (pRow->pOwner->pfnOnList != NULL && pRow->pOwner->pfnOnList(uMsg, wParam, lParam))
        return 0;

    if (uMsg == WM_MOUSEMOVE)
        UpdateTip(pRow, FromClient(pRow, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
    else if (uMsg == WM_MOUSEWHEEL)
    {
        OnWheel(pRow, GET_WHEEL_DELTA_WPARAM(wParam));
        return 0;
    }

    /* A list takes the keyboard with the first click. */
    if (!pRow->pOwner->fKeys)
    {
        switch (uMsg)
        {
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            iAt = FromClient(pRow, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (iAt >= 0 && uMsg == WM_LBUTTONDBLCLK)
                pRow->pOwner->pfnOpen(iAt);
            else if (iAt >= 0)
                pRow->pOwner->pfnChoose(iAt);
            return 0;

        case WM_LBUTTONUP:
            return 0;

        /* Given by a screen reader: it goes on to where the keyboard is for the one chosen. */
        case WM_SETFOCUS:
            pRow->pOwner->pfnChoose(IconRow_GetChosen(pRow));
            return 0;
        }
    }

    return CallWindowProcW(s_pfnList, hwnd, uMsg, wParam, lParam);
}

/* A button takes the keyboard with a click as well; this one is pressed without. */
static LRESULT CALLBACK TurnProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ICONROW *pRow = FromControl(hwnd);
    BOOL fPushed;
    POINT pt;
    RECT rc;

    if (!pRow->pOwner->fKeys)
    {
        switch (uMsg)
        {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            SetCapture(hwnd);
            SendMessageW(hwnd, BM_SETSTATE, TRUE, 0);
            return 0;

        case WM_LBUTTONUP:
            fPushed = (SendMessageW(hwnd, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
            SendMessageW(hwnd, BM_SETSTATE, FALSE, 0);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            pt.x = GET_X_LPARAM(lParam);
            pt.y = GET_Y_LPARAM(lParam);
            GetClientRect(hwnd, &rc);
            if (fPushed && PtInRect(&rc, pt))
                SendMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(hwnd), BN_CLICKED), (LPARAM)hwnd);
            return 0;

        case WM_SETFOCUS:
            pRow->pOwner->pfnChoose(IconRow_GetChosen(pRow));
            return 0;
        }
    }

    return CallWindowProcW(s_pfnButton, hwnd, uMsg, wParam, lParam);
}

static void OnCommand(ICONROW *pRow, WORD id, WORD nCode)
{
    if (id == pRow->pOwner->idList)
    {
        if (nCode == LBN_DBLCLK)
            pRow->pOwner->pfnOpen(IconRow_GetChosen(pRow));
        else if (nCode == LBN_SELCHANGE)
            UpdateTurns(pRow);
    }
    else if (nCode == BN_CLICKED)
        OnTurn(pRow, id == pRow->pOwner->idNext ? 1 : -1);
}

BOOL IconRow_OnMessage(ICONROW *pRow, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT *plResult)
{
    const DRAWITEMSTRUCT *pdis;

    *plResult = 0;
    if (pRow->hwndList == NULL)
        return FALSE;

    switch (uMsg)
    {
    case WM_OPENLINE:
        if ((int)wParam >= 0 && (int)wParam < pRow->cItems)
            pRow->pOwner->pfnOpen((int)wParam);
        return TRUE;

    case WM_COMMAND:
        OnCommand(pRow, LOWORD(wParam), HIWORD(wParam));
        return TRUE;

    case WM_DRAWITEM:
        pdis = (const DRAWITEMSTRUCT *)lParam;
        if (pdis->CtlType == ODT_BUTTON)
            PaintTurn(pRow, pdis);
        else if (pdis->itemID < (UINT)pRow->cItems)
            PaintItem(pRow, pdis);
        *plResult = TRUE;
        return TRUE;

    case WM_CTLCOLORLISTBOX:
        *plResult = (LRESULT)GetBackBrush(pRow, (HDC)wParam);
        return TRUE;
    }
    return FALSE;
}

/* ---- Making it ---- */

static HWND MakeControl(ICONROW *pRow, const WCHAR *pszClass, DWORD dwStyle, UINT id, WNDPROC pfnProc, WNDPROC *ppfnOld)
{
    HWND hwnd = CreateWindowExW(0, pszClass, NULL, WS_CHILD | dwStyle, 0, 0, 0, 0, pRow->hwnd, (HMENU)(UINT_PTR)id,
        g_hInst, NULL);

    if (hwnd != NULL)
    {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)pRow);
        *ppfnOld = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)pfnProc);
    }
    return hwnd;
}

BOOL IconRow_Create(ICONROW *pRow, const ICONROWOWNER *pOwner, HWND hwnd)
{
    pRow->pOwner = pOwner;
    pRow->hwnd = hwnd;
    pRow->iTip = -1;
    pRow->cShown = 1;
    pRow->hwndPrevious = MakeControl(pRow, L"BUTTON", BS_OWNERDRAW, pRow->pOwner->idPrevious, TurnProc, &s_pfnButton);
    pRow->hwndList = MakeControl(pRow, L"LISTBOX", WS_VISIBLE | LBS_NOTIFY | LBS_MULTICOLUMN | LBS_OWNERDRAWFIXED |
        LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT, pRow->pOwner->idList, ListProc, &s_pfnList);
    pRow->hwndNext = MakeControl(pRow, L"BUTTON", BS_OWNERDRAW, pRow->pOwner->idNext, TurnProc, &s_pfnButton);
    if (pRow->hwndPrevious == NULL || pRow->hwndList == NULL || pRow->hwndNext == NULL)
        return FALSE;

    A11y_SetLineAction(pRow->hwndList, WM_OPENLINE);
    MakeTip(pRow);
    return TRUE;
}

void IconRow_Free(ICONROW *pRow)
{
    if (pRow->hFont != NULL)
        DeleteObject(pRow->hFont);
    pRow->hFont = NULL;
    pRow->hwnd = NULL;
    pRow->hwndList = NULL;
    pRow->hwndPrevious = NULL;
    pRow->hwndNext = NULL;
    pRow->hwndTip = NULL;       /* it goes with the window it belongs to */
    pRow->iTip = -1;
    pRow->cItems = 0;
    pRow->nWheel = 0;
}
