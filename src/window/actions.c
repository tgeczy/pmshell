/*
 * ACTIONS.C
 *   The "Actions" toolbar.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "actions.h"
#include "dpi.h"
#include "a11y.h"
#include "desks.h"
#include "desktop.h"
#include "util.h"

static const struct {
    UINT idCommand;
    UINT idsText;
    UINT idIcon;
    BOOL fTray;             /* only while there is a notification area */
} c_aActions[] = {
    { IDM_ACTION_TRAYICONS, IDS_ACTION_TRAYICONS, IDI_TRAY,  TRUE },
    { IDM_ACTION_NOTES,     IDS_ACTION_NOTES,     IDI_NOTES, TRUE },
    { IDM_ACTION_TASKS,     IDS_ACTION_TASKS,     IDI_TASKS, TRUE },
    { IDM_ACTION_DESKTOP,   IDS_ACTION_DESKTOP,   IDI_DESKTOP, FALSE },
    { IDM_ACTION_HOME,      IDS_ACTION_HOME,      IDI_HOME,  FALSE },
    { IDM_ACTION_DESKS,     IDS_DESKWORD,         IDI_DESKS, FALSE },
};

static HWND    s_hwndBar;
static WNDPROC s_pfnBar;
static BOOL    s_fWords;        /* to see, not only for the tooltip and a screen reader */
static int     s_cxWithWords;
static BOOL    s_fTray;
static int     s_iCurrent;      /* the button the keyboard is on, or was on last */

static int CountButtons(void)
{
    return (int)SendMessageW(s_hwndBar, TB_BUTTONCOUNT, 0, 0);
}

/* The toolbar itself tells a screen reader which button it is. */
static void GoTo(int iButton)
{
    s_iCurrent = iButton;
    SendMessageW(s_hwndBar, TB_SETHOTITEM, (WPARAM)iButton, 0);
}

static LRESULT CALLBACK BarProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult = CallWindowProcW(s_pfnBar, hwnd, uMsg, wParam, lParam);

    /* Back on the button where the keyboard was, after a dialog for example. */
    if (uMsg == WM_SETFOCUS)
        GoTo(min(s_iCurrent, CountButtons() - 1));

    return lResult;
}

int Actions_GetPictureSize(void)
{
    return MulDiv(Dpi_Metric(SM_CXSMICON), 3, 2);
}

static HIMAGELIST LoadPictures(void)
{
    int cx = Actions_GetPictureSize();
    int cy = cx;
    HIMAGELIST himl = ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, ARRAYSIZE(c_aActions), 0);
    HICON hIcon;
    UINT i;

    for (i = 0; himl != NULL && i < ARRAYSIZE(c_aActions); i++)
    {
        hIcon = LoadImageW(g_hInst, MAKEINTRESOURCEW(c_aActions[i].idIcon), IMAGE_ICON, cx, cy, 0);
        ImageList_ReplaceIcon(himl, -1, hIcon);
        DestroyIcon(hIcon);
    }

    return himl;
}

BOOL Actions_Create(HWND hwndFrame, HFONT hFont)
{
    s_hwndBar = CreateWindowExW(0, TOOLBARCLASSNAMEW, NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TOOLTIPS |
        CCS_NODIVIDER | CCS_NORESIZE | CCS_NOPARENTALIGN,
        0, 0, 0, 0, hwndFrame, (HMENU)(UINT_PTR)IDC_ACTIONS, g_hInst, NULL);
    if (s_hwndBar == NULL)
        return FALSE;

    s_pfnBar = (WNDPROC)SetWindowLongPtrW(s_hwndBar, GWLP_WNDPROC, (LONG_PTR)BarProc);
    SendMessageW(s_hwndBar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    /* A button always has its word, for the tooltip and a screen reader; whether it is seen is a style of the button. */
    SendMessageW(s_hwndBar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);
    SendMessageW(s_hwndBar, WM_SETFONT, (WPARAM)hFont, FALSE);
    SendMessageW(s_hwndBar, TB_SETIMAGELIST, 0, (LPARAM)LoadPictures());
    A11y_SetName(s_hwndBar, Str_Load(IDS_ACTIONSNAME));

    Actions_ShowTray(FALSE);
    return TRUE;
}

static int GetWidth(void)
{
    SIZE size;

    return SendMessageW(s_hwndBar, TB_GETMAXSIZE, 0, (LPARAM)&size) ? size.cx : 0;
}

static void ShowWords(BOOL fShow)
{
    WCHAR szText[64];
    TBBUTTONINFOW tbi;
    TBBUTTON tb;
    int i;

    if (fShow == s_fWords)
        return;

    s_fWords = fShow;
    for (i = 0; i < CountButtons(); i++)
    {
        if (!SendMessageW(s_hwndBar, TB_GETBUTTON, (WPARAM)i, (LPARAM)&tb))
            continue;

        /* The bar measures a button again only when it is given its text. */
        ZeroMemory(&tbi, sizeof(tbi));
        tbi.cbSize = sizeof(tbi);
        tbi.dwMask = TBIF_TEXT;
        tbi.pszText = szText;
        tbi.cchText = ARRAYSIZE(szText);
        SendMessageW(s_hwndBar, TB_GETBUTTONINFOW, (WPARAM)tb.idCommand, (LPARAM)&tbi);

        tbi.dwMask = TBIF_TEXT | TBIF_STYLE;
        tbi.fsStyle = (BYTE)(BTNS_BUTTON | BTNS_AUTOSIZE | (fShow ? BTNS_SHOWTEXT : 0));
        SendMessageW(s_hwndBar, TB_SETBUTTONINFOW, (WPARAM)tb.idCommand, (LPARAM)&tbi);
    }
    SendMessageW(s_hwndBar, TB_AUTOSIZE, 0, 0);
}

void Actions_ShowTray(BOOL fShow)
{
    BOOL fHadFocus = Actions_HasFocus();
    int iBefore = s_iCurrent;
    WCHAR szDesk[64];
    TBBUTTON tb;
    RECT rc;
    UINT i;

    while (SendMessageW(s_hwndBar, TB_DELETEBUTTON, 0, 0))
        ;

    for (i = 0; i < ARRAYSIZE(c_aActions); i++)
    {
        if ((c_aActions[i].fTray && !fShow) || (c_aActions[i].idCommand == IDM_ACTION_DESKTOP && !Desktop_IsThere()) ||
            (c_aActions[i].idCommand == IDM_ACTION_DESKS && Desks_Count() < 2))
            continue;

        ZeroMemory(&tb, sizeof(tb));
        tb.iBitmap = (int)i;
        tb.idCommand = (int)c_aActions[i].idCommand;
        tb.fsState = TBSTATE_ENABLED;
        tb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
        Desks_GetText(szDesk, ARRAYSIZE(szDesk));
        tb.iString = c_aActions[i].idCommand == IDM_ACTION_DESKS ? (INT_PTR)szDesk :
            (INT_PTR)Str_Load(c_aActions[i].idsText);
        SendMessageW(s_hwndBar, TB_ADDBUTTONSW, 1, (LPARAM)&tb);
    }

    s_fWords = TRUE;
    s_cxWithWords = GetWidth();
    s_fTray = fShow;
    s_iCurrent = max(0, min(iBefore, CountButtons() - 1));
    if (fHadFocus)
        GoTo(s_iCurrent);

    /* The bar beside it moves. */
    if (GetClientRect(GetParent(s_hwndBar), &rc))
        SendMessageW(GetParent(s_hwndBar), WM_SIZE, SIZE_RESTORED, MAKELPARAM(rc.right, rc.bottom));
}

void Actions_UpdateDesks(void)
{
    if (s_hwndBar != NULL && IsWindow(s_hwndBar))
        Actions_ShowTray(s_fTray);
}

void Actions_TellFocus(void)
{
    if (!Actions_HasFocus())
        return;

    SendMessageW(s_hwndBar, TB_SETHOTITEM, (WPARAM)-1, 0);
    GoTo(max(0, min(s_iCurrent, CountButtons() - 1)));
}

int Actions_GetWidthWithWords(void)
{
    return s_cxWithWords;
}

void Actions_OnNewDpi(void)
{
    HIMAGELIST himlOld = (HIMAGELIST)SendMessageW(s_hwndBar, TB_SETIMAGELIST, 0, (LPARAM)LoadPictures());
    BOOL fWords = s_fWords;

    if (himlOld != NULL)
        ImageList_Destroy(himlOld);

    /* A button is measured again when it gets its text again. */
    ShowWords(!fWords);
    ShowWords(fWords);
}

int Actions_Layout(int x, int y, int cyRow, BOOL fWords)
{
    SIZE size;

    ShowWords(fWords);

    if (!SendMessageW(s_hwndBar, TB_GETMAXSIZE, 0, (LPARAM)&size))
        return 0;

    /* In the middle of the row, or from its top if it is the taller one. */
    MoveWindow(s_hwndBar, x, y + max(0, (cyRow - size.cy) / 2), size.cx, min(size.cy, cyRow), TRUE);
    return size.cx;
}

BOOL Actions_HasFocus(void)
{
    return s_hwndBar != NULL && GetFocus() == s_hwndBar;
}

void Actions_Focus(void)
{
    SetFocus(s_hwndBar);
}

BOOL Actions_OnKey(UINT vkKey)
{
    int cButtons = CountButtons();
    TBBUTTON tb;

    if (cButtons == 0)
        return FALSE;

    switch (vkKey)
    {
    case VK_LEFT:
    case VK_UP:
        GoTo((s_iCurrent + cButtons - 1) % cButtons);
        return TRUE;

    case VK_RIGHT:
    case VK_DOWN:
        GoTo((s_iCurrent + 1) % cButtons);
        return TRUE;

    case VK_HOME:
        GoTo(0);
        return TRUE;

    case VK_END:
        GoTo(cButtons - 1);
        return TRUE;

    case VK_RETURN:
    case VK_SPACE:
        if (SendMessageW(s_hwndBar, TB_GETBUTTON, (WPARAM)s_iCurrent, (LPARAM)&tb))
            PostMessageW(g_hwndFrame, WM_COMMAND, (WPARAM)tb.idCommand, 0);
        return TRUE;
    }

    return FALSE;
}
