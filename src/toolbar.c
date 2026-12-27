/*
 * TOOLBAR.C
 *   The bar under the menu: the "Show all groups" button, the main
 *   actions and the search box, and the Tab key that goes round them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toolbar.h"
#include "actions.h"
#include "search.h"
#include "util.h"
#include "workspace.h"

#define BAR_MARGIN          4
#define BUTTON_PADDING      24

static HWND  s_hwndGroups;      /* the "Show all groups" button */
static HFONT s_hFont;
static int   s_cyRow;           /* height of the controls */
static int   s_cxGroups;        /* width of the button */

/* The font of message boxes: what the rest of Windows writes its controls in. */
static HFONT CreateBarFont(void)
{
    NONCLIENTMETRICSW ncm;
    HFONT hFont = NULL;

    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        hFont = CreateFontIndirectW(&ncm.lfMessageFont);

    return hFont ? hFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

/* Takes the height of a row and the width of the button from the font. */
static void MeasureBar(HWND hwndFrame, const WCHAR *pszButton)
{
    TEXTMETRICW tm;
    SIZE size;
    HDC hdc = GetDC(hwndFrame);
    HFONT hFontOld = SelectObject(hdc, s_hFont);

    GetTextMetricsW(hdc, &tm);
    GetTextExtentPoint32W(hdc, pszButton, lstrlenW(pszButton), &size);

    SelectObject(hdc, hFontOld);
    ReleaseDC(hwndFrame, hdc);

    s_cyRow = tm.tmHeight + 8;
    s_cxGroups = size.cx + BUTTON_PADDING;
}

BOOL Toolbar_Create(HWND hwndFrame)
{
    const WCHAR *pszButton = Str_Load(IDS_GROUPSBUTTON);

    s_hFont = CreateBarFont();
    MeasureBar(hwndFrame, pszButton);

    /* The button sends the command of the Window menu's Groups entry. */
    s_hwndGroups = CreateWindowExW(0, L"BUTTON", pszButton,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 0, 0, hwndFrame, (HMENU)(UINT_PTR)IDM_WINDOW_GROUPS, g_hInst, NULL);

    if (s_hwndGroups == NULL)
        return FALSE;

    SendMessageW(s_hwndGroups, WM_SETFONT, (WPARAM)s_hFont, FALSE);

    return Actions_Create(hwndFrame, s_hFont) && Search_Create(hwndFrame, s_hFont);
}

int Toolbar_Layout(int cxFrame)
{
    int xActions = s_cxGroups + 3 * BAR_MARGIN;
    int xSearch = xActions + Actions_Layout(xActions, BAR_MARGIN, s_cyRow) + 2 * BAR_MARGIN;

    MoveWindow(s_hwndGroups, BAR_MARGIN, BAR_MARGIN, s_cxGroups, s_cyRow, TRUE);
    Search_Layout(xSearch, BAR_MARGIN, max(0, cxFrame - xSearch - BAR_MARGIN), s_cyRow);

    return s_cyRow + 2 * BAR_MARGIN;
}

/* TRUE if the keyboard is in a group: on its list, or on the MDI client. */
static BOOL IsInGroups(HWND hwndFocus)
{
    return hwndFocus == g_hwndMDI || IsChild(g_hwndMDI, hwndFocus);
}

/*
 * Tab goes from the groups to the button, to the main actions, to the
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
