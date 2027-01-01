/*
 * EXITBUTTONS.C
 *   Exit Windows with a button for each choice: see exitbuttons.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exitbuttons.h"
#include "exitpic.h"
#include "exitwin.h"
#include "gradient.h"
#include "sysint.h"
#include "textdlg.h"
#include "util.h"

/* All in dialog units, which grow with the font and the screen. */
#define BUTTON_CX       66
#define BUTTON_CY       58
#define BUTTON_GAP      4
#define PICTURE_CY      28
#define PICTURE_TOP     5
#define WORD_TOP        36
#define MARGIN          12
#define BAND_CY         28      /* above with the question, and below with Cancel */
#define CANCEL_CX       50
#define CANCEL_CY       14

#define ROW_MOST        3       /* so many in a row, and one more if there are more than two rows of them */

#define CR_BAND         RGB(16, 44, 112)
#define CR_TOP          RGB(64, 104, 188)
#define CR_BOTTOM       RGB(36, 68, 148)
#define CR_LINE         RGB(160, 190, 240)
#define CR_ON           RGB(24, 52, 124)
#define CR_WORD         RGB(255, 255, 255)

typedef struct EXITBUTTONS {
    const int *pnHow;
    UINT    cHow;
    UINT    cRow;               /* buttons in a row */
    BOOL    fContrast;
    HFONT   hfontWord;
    HFONT   hfontQuestion;
    HBRUSH  hbrBand;
    WNDPROC pfnButton;
    HWND    hwndMouse;          /* the button the mouse is on */
} EXITBUTTONS;

static EXITBUTTONS s_eb;

static BOOL IsHighContrast(void)
{
    HIGHCONTRASTW hc;

    hc.cbSize = sizeof(hc);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
}

static int UnitsX(HWND hwndDlg, int n)
{
    RECT rc;

    SetRect(&rc, 0, 0, n, 0);
    MapDialogRect(hwndDlg, &rc);
    return rc.right;
}

static int UnitsY(HWND hwndDlg, int n)
{
    RECT rc;

    SetRect(&rc, 0, 0, 0, n);
    MapDialogRect(hwndDlg, &rc);
    return rc.bottom;
}

/* ---- The buttons ---- */

/* The button above or below this one. In the last row there may be none; then it stays. */
static void GoUpOrDown(HWND hwnd, BOOL fDown)
{
    int i = GetDlgCtrlID(hwnd) - IDC_EXITBUTTON + (fDown ? (int)s_eb.cRow : -(int)s_eb.cRow);

    if (i >= 0 && i < (int)s_eb.cHow)
        SetFocus(GetDlgItem(GetParent(hwnd), IDC_EXITBUTTON + i));
}

static LRESULT CALLBACK ButtonProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    TRACKMOUSEEVENT tme;
    const MSG *pmsg = (const MSG *)lParam;

    switch (uMsg)
    {
    /* Enter presses the one the keyboard is on. A button that is drawn by its owner would leave that to another. */
    case WM_GETDLGCODE:
        if (pmsg != NULL && pmsg->message == WM_KEYDOWN && (pmsg->wParam == VK_UP || pmsg->wParam == VK_DOWN))
            return DLGC_BUTTON | DLGC_WANTMESSAGE;
        return DLGC_BUTTON | (GetFocus() == hwnd ? DLGC_DEFPUSHBUTTON : DLGC_UNDEFPUSHBUTTON);

    case BM_SETSTYLE:
        return 0;

    case WM_KEYDOWN:
        if (wParam != VK_UP && wParam != VK_DOWN)
            break;
        GoUpOrDown(hwnd, wParam == VK_DOWN);
        return 0;

    case WM_MOUSEMOVE:
        if (s_eb.hwndMouse == hwnd)
            break;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        tme.dwHoverTime = 0;
        if (TrackMouseEvent(&tme))
            s_eb.hwndMouse = hwnd;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case WM_MOUSELEAVE:
        if (s_eb.hwndMouse == hwnd)
            s_eb.hwndMouse = NULL;
        InvalidateRect(hwnd, NULL, FALSE);
        break;
    }

    return CallWindowProcW(s_eb.pfnButton, hwnd, uMsg, wParam, lParam);
}

static void AddButtons(HWND hwndDlg)
{
    HWND hwndAfter = GetDlgItem(hwndDlg, IDC_TEXTABOVE);
    WCHAR szName[64];
    UINT i;

    for (i = 0; i < s_eb.cHow; i++)
    {
        RECT rc;
        HWND hwnd;

        if (!ExitWin_GetName(s_eb.pnHow[i], szName, ARRAYSIZE(szName)))
            continue;
        rc.left = MARGIN + (int)(i % s_eb.cRow) * (BUTTON_CX + BUTTON_GAP);
        rc.top = BAND_CY + MARGIN / 2 + (int)(i / s_eb.cRow) * (BUTTON_CY + BUTTON_GAP);
        rc.right = rc.left + BUTTON_CX;
        rc.bottom = rc.top + BUTTON_CY;
        MapDialogRect(hwndDlg, &rc);

        hwnd = CreateWindowExW(0, L"BUTTON", szName,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | (i == 0 ? WS_GROUP : 0),
            rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            hwndDlg, (HMENU)(UINT_PTR)(IDC_EXITBUTTON + i), g_hInst, NULL);
        if (hwnd == NULL)
            continue;

        SendMessageW(hwnd, WM_SETFONT, (WPARAM)s_eb.hfontWord, FALSE);
        s_eb.pfnButton = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)ButtonProc);
        SetWindowPos(hwnd, hwndAfter, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        hwndAfter = hwnd;
    }
}

/* ---- How it looks ---- */

static void DrawBack(HWND hwndDlg, HDC hdc)
{
    RECT rc;
    HBRUSH hbr;
    int cyBand = UnitsY(hwndDlg, BAND_CY);

    GetClientRect(hwndDlg, &rc);
    if (s_eb.fContrast)
    {
        FillRect(hdc, &rc, GetSysColorBrush(COLOR_WINDOW));
        return;
    }

    FillRect(hdc, &rc, s_eb.hbrBand);
    InflateRect(&rc, 0, -cyBand);
    hbr = CreateSolidBrush(CR_LINE);
    FillRect(hdc, &rc, hbr);
    DeleteObject(hbr);
    InflateRect(&rc, 0, -max(1, UnitsY(hwndDlg, 1) / 2));
    Gradient_Fill(hdc, &rc, CR_TOP, CR_BOTTOM);
}

static void DrawButton(HWND hwndDlg, const DRAWITEMSTRUCT *pdis)
{
    HDC hdc = pdis->hDC;
    RECT rc = pdis->rcItem;
    RECT rcWord = rc;
    WCHAR szName[64];
    BOOL fFocus = (pdis->itemState & ODS_FOCUS) != 0;
    BOOL fPressed = (pdis->itemState & ODS_SELECTED) != 0;
    BOOL fOn = fFocus || s_eb.hwndMouse == pdis->hwndItem;
    COLORREF crWord = s_eb.fContrast ? GetSysColor(fFocus ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) : CR_WORD;
    int cxPicture = UnitsY(hwndDlg, PICTURE_CY);
    int nMoved = fPressed ? max(1, UnitsY(hwndDlg, 1) / 2) : 0;
    UINT i = pdis->CtlID - IDC_EXITBUTTON;
    HGDIOBJ hfontBefore;
    POINT pt;

    /* What is behind it is the dialog's. */
    pt.x = pt.y = 0;
    MapWindowPoints(pdis->hwndItem, hwndDlg, &pt, 1);
    SetViewportOrgEx(hdc, -pt.x, -pt.y, &pt);
    DrawBack(hwndDlg, hdc);
    SetViewportOrgEx(hdc, pt.x, pt.y, NULL);

    if (fOn)
    {
        /* The keyboard has the thick frame and the mouse a thin one. */
        HPEN hpen = CreatePen(PS_INSIDEFRAME, fFocus ? max(2, UnitsY(hwndDlg, 1)) : 1, crWord);
        HBRUSH hbr = CreateSolidBrush(!s_eb.fContrast ? CR_ON : GetSysColor(fFocus ? COLOR_HIGHLIGHT : COLOR_WINDOW));
        HGDIOBJ hpenBefore = SelectObject(hdc, hpen);
        HGDIOBJ hbrBefore = SelectObject(hdc, hbr);
        int nRound = UnitsY(hwndDlg, 6);

        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, nRound, nRound);
        SelectObject(hdc, hbrBefore);
        SelectObject(hdc, hpenBefore);
        DeleteObject(hbr);
        DeleteObject(hpen);
    }

    if (i < s_eb.cHow)
        ExitPic_Draw(hdc, (rc.right - cxPicture) / 2 + nMoved, UnitsY(hwndDlg, PICTURE_TOP) + nMoved, cxPicture,
            s_eb.pnHow[i], s_eb.fContrast ? crWord : CLR_INVALID);

    GetWindowTextW(pdis->hwndItem, szName, ARRAYSIZE(szName));
    hfontBefore = SelectObject(hdc, s_eb.hfontWord);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, crWord);
    rcWord.top = UnitsY(hwndDlg, WORD_TOP);
    InflateRect(&rcWord, -UnitsX(hwndDlg, 2), 0);
    OffsetRect(&rcWord, nMoved, nMoved);
    DrawTextW(hdc, szName, -1, &rcWord, DT_CENTER | DT_WORDBREAK | (pdis->itemState & ODS_NOACCEL ? DT_HIDEPREFIX : 0));
    SelectObject(hdc, hfontBefore);
}

/* ---- The dialog ---- */

static void MakeFonts(HWND hwndDlg)
{
    LOGFONTW lf;

    if (GetObjectW((HFONT)SendMessageW(hwndDlg, WM_GETFONT, 0, 0), sizeof(lf), &lf) == 0)
        return;

    lf.lfWeight = FW_BOLD;
    s_eb.hfontWord = CreateFontIndirectW(&lf);
    lf.lfHeight = MulDiv(lf.lfHeight, 3, 2);
    s_eb.hfontQuestion = CreateFontIndirectW(&lf);
}

/* The question is large, but never so large that it is cut off. */
static void FitQuestion(HWND hwndQuestion)
{
    WCHAR szQuestion[128];
    LOGFONTW lf;
    RECT rc;
    SIZE size;
    HDC hdc = GetDC(hwndQuestion);
    HGDIOBJ hfontBefore = SelectObject(hdc, s_eb.hfontQuestion);

    GetClientRect(hwndQuestion, &rc);
    GetTextExtentPoint32W(hdc, szQuestion, GetWindowTextW(hwndQuestion, szQuestion, ARRAYSIZE(szQuestion)), &size);
    SelectObject(hdc, hfontBefore);
    ReleaseDC(hwndQuestion, hdc);

    /* A little room is left, as letters do not shrink evenly. */
    if (size.cx > MulDiv(rc.right, 24, 25) && GetObjectW(s_eb.hfontQuestion, sizeof(lf), &lf) != 0)
    {
        DeleteObject(s_eb.hfontQuestion);
        lf.lfHeight = MulDiv(lf.lfHeight, MulDiv(rc.right, 24, 25), size.cx);
        s_eb.hfontQuestion = CreateFontIndirectW(&lf);
    }
    SendMessageW(hwndQuestion, WM_SETFONT, (WPARAM)s_eb.hfontQuestion, FALSE);
}

/* As large as its buttons need, in the middle of the screen PMShell is on. */
static void Place(HWND hwndDlg)
{
    UINT cRows = (s_eb.cHow + s_eb.cRow - 1) / s_eb.cRow;
    int cxUnits = 2 * MARGIN + (int)s_eb.cRow * (BUTTON_CX + BUTTON_GAP) - BUTTON_GAP;
    int cyUnits = 2 * BAND_CY + MARGIN + (int)cRows * (BUTTON_CY + BUTTON_GAP) - BUTTON_GAP;
    HWND hwndOwner = GetWindow(hwndDlg, GW_OWNER);
    MONITORINFO mi;
    RECT rc, rcQuestion, rcCancel;

    SetRect(&rcQuestion, MARGIN, (BAND_CY - 14) / 2, cxUnits - MARGIN, (BAND_CY - 14) / 2 + 14);
    SetRect(&rcCancel, cxUnits - MARGIN - CANCEL_CX, cyUnits - (BAND_CY + CANCEL_CY) / 2, CANCEL_CX, CANCEL_CY);
    SetRect(&rc, 0, 0, cxUnits, cyUnits);
    MapDialogRect(hwndDlg, &rcQuestion);
    MapDialogRect(hwndDlg, &rcCancel);
    MapDialogRect(hwndDlg, &rc);

    MoveWindow(GetDlgItem(hwndDlg, IDC_TEXTABOVE), rcQuestion.left, rcQuestion.top,
        rcQuestion.right - rcQuestion.left, rcQuestion.bottom - rcQuestion.top, FALSE);
    MoveWindow(GetDlgItem(hwndDlg, IDCANCEL), rcCancel.left, rcCancel.top, rcCancel.right, rcCancel.bottom, FALSE);

    AdjustWindowRectEx(&rc, (DWORD)GetWindowLongPtrW(hwndDlg, GWL_STYLE), FALSE,
        (DWORD)GetWindowLongPtrW(hwndDlg, GWL_EXSTYLE));
    OffsetRect(&rc, -rc.left, -rc.top);

    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(hwndOwner != NULL ? hwndOwner : hwndDlg, MONITOR_DEFAULTTONEAREST), &mi);
    SetWindowPos(hwndDlg, NULL, mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - rc.right) / 2,
        mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - rc.bottom) / 2, rc.right, rc.bottom,
        SWP_NOZORDER | SWP_NOACTIVATE);
}

static INT_PTR CALLBACK ExitButtonsProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    RECT rc;
    HDC hdc;
    POINT pt;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        /* No bar with a title, but the window has its name all the same. */
        SetWindowTextW(hwndDlg, Str_Load(IDS_EXITTITLE));
        MakeFonts(hwndDlg);
        Place(hwndDlg);
        FitQuestion(GetDlgItem(hwndDlg, IDC_TEXTABOVE));
        AddButtons(hwndDlg);
        SetFocus(GetDlgItem(hwndDlg, IDC_EXITBUTTON));
        return FALSE;

    case WM_ERASEBKGND:
        DrawBack(hwndDlg, (HDC)wParam);
        SetWindowLongPtrW(hwndDlg, DWLP_MSGRESULT, TRUE);
        return TRUE;

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        hdc = (HDC)wParam;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, s_eb.fContrast ? GetSysColor(COLOR_WINDOWTEXT) : CR_WORD);
        return (INT_PTR)(s_eb.fContrast ? GetSysColorBrush(COLOR_WINDOW) : s_eb.hbrBand);

    case WM_DRAWITEM:
        DrawButton(hwndDlg, (const DRAWITEMSTRUCT *)lParam);
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL)
            EndDialog(hwndDlg, EXITWIN_NOTHING);
        else if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) >= IDC_EXITBUTTON &&
            LOWORD(wParam) < IDC_EXITBUTTON + s_eb.cHow)
            EndDialog(hwndDlg, s_eb.pnHow[LOWORD(wParam) - IDC_EXITBUTTON]);
        return TRUE;

    /* It can be moved by whatever is not a button, as it has no title bar. */
    case WM_NCHITTEST:
        GetClientRect(hwndDlg, &rc);
        MapWindowPoints(hwndDlg, NULL, (POINT *)&rc, 2);
        pt.x = (short)LOWORD(lParam);
        pt.y = (short)HIWORD(lParam);
        if (!PtInRect(&rc, pt))
            break;
        SetWindowLongPtrW(hwndDlg, DWLP_MSGRESULT, HTCAPTION);
        return TRUE;
    }

    return FALSE;
}

INT_PTR ExitButtons_Ask(HWND hwndOwner, const int *pnHow, UINT cHow)
{
    INT_PTR nHow;

    ZeroMemory(&s_eb, sizeof(s_eb));
    s_eb.pnHow = pnHow;
    s_eb.cHow = min(cHow, EXITBUTTONS_MAX);
    s_eb.cRow = s_eb.cHow > 2 * ROW_MOST ? ROW_MOST + 1 : min(s_eb.cHow, ROW_MOST);
    s_eb.fContrast = IsHighContrast();
    s_eb.hbrBand = CreateSolidBrush(CR_BAND);

    nHow = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_EXITBUTTONS), hwndOwner, ExitButtonsProc, 0);

    DeleteObject(s_eb.hbrBand);
    if (s_eb.hfontWord != NULL)
        DeleteObject(s_eb.hfontWord);
    if (s_eb.hfontQuestion != NULL)
        DeleteObject(s_eb.hfontQuestion);
    return nHow;
}
