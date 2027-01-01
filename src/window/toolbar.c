/*
 * TOOLBAR.C
 *   The bar under the menu: the "Manage groups" button, the
 *   actions and the search box, and the Tab key that goes round them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toolbar.h"
#include "dpi.h"
#include "a11y.h"
#include "actions.h"
#include "buttonpic.h"
#include "clock.h"
#include "search.h"
#include "util.h"
#include "workspace.h"

#define BAR_MARGIN          4
#define BUTTON_PADDING      10
#define FIND_LEAST          220     /* narrower than this the words on the buttons make way for the Find box */

static HWND  s_hwndGroups;      /* the "Manage groups" button */
static HFONT s_hFont;
static int   s_cyText;          /* height of the Find box */
static int   s_cyRow;           /* height of the buttons, which have pictures; also their width without a word */
static int   s_cxGroups;        /* width of the button with its word */
static BOOL  s_fPicture;        /* it has one, and can do without the word */

/* The font of message boxes: what the rest of Windows writes its controls in. */
static HFONT CreateBarFont(void)
{
    NONCLIENTMETRICSW ncm;
    HFONT hFont = NULL;

    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
    {
        ncm.lfMessageFont.lfHeight = Dpi_Scale(ncm.lfMessageFont.lfHeight);
        hFont = CreateFontIndirectW(&ncm.lfMessageFont);
    }

    return hFont ? hFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

static void MeasureBar(HWND hwndFrame)
{
    const WCHAR *pszWord = Str_Load(IDS_GROUPSWORD);
    TEXTMETRICW tm;
    SIZE size = { 0, 0 };
    HDC hdc = GetDC(hwndFrame);
    HFONT hFontOld = SelectObject(hdc, s_hFont);

    GetTextMetricsW(hdc, &tm);
    GetTextExtentPoint32W(hdc, pszWord, lstrlenW(pszWord), &size);

    SelectObject(hdc, hFontOld);
    ReleaseDC(hwndFrame, hdc);

    s_cyText = tm.tmHeight + 8;
    s_cyRow = max(s_cyText, Actions_GetPictureSize() + BUTTON_PADDING);
    s_cxGroups = s_cyRow + size.cx + BUTTON_PADDING;
}

static void AddTooltip(HWND hwndFrame, HWND hwndControl, const WCHAR *pszText)
{
    HWND hwndTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP,
        0, 0, 0, 0, hwndFrame, NULL, g_hInst, NULL);
    TOOLINFOW ti;

    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = hwndFrame;
    ti.uId = (UINT_PTR)hwndControl;
    ti.lpszText = (WCHAR *)pszText;
    SendMessageW(hwndTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

BOOL Toolbar_Create(HWND hwndFrame)
{
    const WCHAR *pszButton = Str_Load(IDS_GROUPSBUTTON);

    s_hFont = CreateBarFont();
    MeasureBar(hwndFrame);

    /* The button sends the command of the Window menu's Groups entry. */
    s_hwndGroups = CreateWindowExW(0, L"BUTTON", Str_Load(IDS_GROUPSWORD),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 0, 0, hwndFrame, (HMENU)(UINT_PTR)IDM_WINDOW_GROUPS, g_hInst, NULL);

    if (s_hwndGroups == NULL)
        return FALSE;

    /* The picture and one word are seen; a screen reader and the tooltip say it in full, with the key. */
    SendMessageW(s_hwndGroups, WM_SETFONT, (WPARAM)s_hFont, FALSE);
    s_fPicture = ButtonPic_Set(s_hwndGroups, IDI_GROUPS, Actions_GetPictureSize(), (s_cyRow - Actions_GetPictureSize()) / 2);
    A11y_SetName(s_hwndGroups, pszButton);
    AddTooltip(hwndFrame, s_hwndGroups, pszButton);

    return Actions_Create(hwndFrame, s_hFont) && Search_Create(hwndFrame, s_hFont) && Clock_Create(hwndFrame, s_hFont);
}

static void SetPicture(void)
{
    s_fPicture = ButtonPic_Set(s_hwndGroups, IDI_GROUPS, Actions_GetPictureSize(), (s_cyRow - Actions_GetPictureSize()) / 2);
}

/* Whatever had the font of the bar gets the new one. */
static BOOL CALLBACK ChangeFont(HWND hwnd, LPARAM lParam)
{
    if ((HFONT)SendMessageW(hwnd, WM_GETFONT, 0, 0) == (HFONT)lParam)
        SendMessageW(hwnd, WM_SETFONT, (WPARAM)s_hFont, FALSE);
    return TRUE;
}

void Toolbar_OnNewDpi(HWND hwndFrame)
{
    HFONT hOld = s_hFont;

    s_hFont = CreateBarFont();
    MeasureBar(hwndFrame);
    EnumChildWindows(hwndFrame, ChangeFont, (LPARAM)hOld);
    DeleteObject(hOld);

    ButtonPic_Free(s_hwndGroups);
    SetPicture();
    Actions_OnNewDpi();
}

int Toolbar_Layout(int cxFrame)
{
    int yText = BAR_MARGIN + (s_cyRow - s_cyText) / 2;
    int xEnd = cxFrame - BAR_MARGIN;
    int cxGroups, xActions, xSearch;
    BOOL fWords;
    RECT rcBar;

    xEnd -= Clock_Layout(xEnd, yText, s_cyText);
    fWords = 5 * BAR_MARGIN + s_cxGroups + Actions_GetWidthWithWords() + FIND_LEAST <= xEnd;
    cxGroups = fWords || !s_fPicture ? s_cxGroups : s_cyRow;
    xActions = cxGroups + 2 * BAR_MARGIN;
    xSearch = xActions + Actions_Layout(xActions, BAR_MARGIN, s_cyRow, fWords) + 2 * BAR_MARGIN;

    MoveWindow(s_hwndGroups, BAR_MARGIN, BAR_MARGIN, cxGroups, s_cyRow, TRUE);
    Search_Layout(xSearch, yText, max(0, xEnd - xSearch), s_cyText);

    /* What has moved leaves its picture behind where another control comes at once. */
    SetRect(&rcBar, 0, 0, cxFrame, s_cyRow + 2 * BAR_MARGIN);
    RedrawWindow(g_hwndFrame, &rcBar, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);

    return rcBar.bottom;
}

/* TRUE if the keyboard is in a group: on its list, or on the MDI client. */
static BOOL IsInGroups(HWND hwndFocus)
{
    return hwndFocus == g_hwndMDI || IsChild(g_hwndMDI, hwndFocus);
}

/*
 * Tab goes from the groups to the button, to the actions, to the
 * search box, and back; Shift+Tab the other way. Leaving the search box forwards is the
 * search's own business: with text in it, Tab goes to the results.
 */
static int OnTab(HWND hwndFocus, BOOL fBack)
{
    if (hwndFocus == s_hwndGroups)
    {
        if (fBack)
            Workspace_FocusActive();
        else
            Actions_Focus();
        return KEY_CONSUMED;
    }

    if (Actions_HasFocus())
    {
        if (fBack)
            SetFocus(s_hwndGroups);
        else
            Search_Focus();
        return KEY_CONSUMED;
    }

    if (Search_HasFocus())
    {
        if (!fBack)
            return KEY_NORMAL;

        Actions_Focus();
        return KEY_CONSUMED;
    }

    if (IsInGroups(hwndFocus))
    {
        if (fBack)
            Search_Focus();
        else
            SetFocus(s_hwndGroups);
        return KEY_CONSUMED;
    }

    return KEY_NORMAL;
}

int Toolbar_PreTranslate(const MSG *pmsg)
{
    HWND hwndFocus = GetFocus();
    BOOL fOnActions = Actions_HasFocus();
    BOOL fOnButton = fOnActions || (hwndFocus != NULL && hwndFocus == s_hwndGroups);

    /* Alt+Enter on a button is not Properties of an item in the group behind. */
    if (pmsg->message == WM_SYSKEYDOWN && pmsg->wParam == VK_RETURN && fOnButton)
        return KEY_NOACCEL;

    if (pmsg->message != WM_KEYDOWN || hwndFocus == NULL)
        return KEY_NORMAL;

    if (pmsg->wParam == VK_TAB && GetKeyState(VK_CONTROL) >= 0)
        return OnTab(hwndFocus, GetKeyState(VK_SHIFT) < 0);

    if (!fOnButton)
        return KEY_NORMAL;

    if (fOnActions && GetKeyState(VK_CONTROL) >= 0 && Actions_OnKey((UINT)pmsg->wParam))
        return KEY_CONSUMED;

    switch (pmsg->wParam)
    {
    case VK_RETURN:
        if (fOnActions)
            return KEY_NOACCEL;

        /* Enter is the accelerator of Open; on the button it presses the button. */
        PostMessageW(g_hwndFrame, WM_COMMAND, IDM_WINDOW_GROUPS, 0);
        return KEY_CONSUMED;

    case VK_F2:
        if (GetKeyState(VK_CONTROL) < 0)
            break;          /* Ctrl+F2 is for the group, wherever the keyboard is */
        return KEY_NOACCEL;

    case VK_DELETE:
    case VK_F7:
    case VK_F8:
        /* None of these acts on the group behind the buttons. */
        return KEY_NOACCEL;
    }

    return KEY_NORMAL;
}
