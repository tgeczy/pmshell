/*
 * TABS.C
 *   A row of tabs in a dialog.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "tabs.h"
#include "util.h"

static HWND        s_hwndDlg;
static HWND        s_hwndTabs;
static const int  *s_pidFirst;
static int         s_cTabs;
static int         s_iUp;
static void      (*s_pfnShown)(HWND);

/* The tab of a control; -1 before the first, s_cTabs for one that is on all of them. */
static int GetTab(HWND hwndControl)
{
    HWND hwnd;
    int iTab = -1;

    for (hwnd = GetWindow(s_hwndDlg, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        if (iTab < s_cTabs && GetDlgCtrlID(hwnd) == s_pidFirst[iTab + 1])
            iTab++;
        if (hwnd == hwndControl)
            return iTab;
    }

    return -1;
}

static void Show(int iUp)
{
    HWND hwnd;
    int iTab = -1;

    s_iUp = iUp;
    SendMessageW(s_hwndDlg, WM_SETREDRAW, FALSE, 0);
    for (hwnd = GetWindow(s_hwndDlg, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        if (iTab < s_cTabs && GetDlgCtrlID(hwnd) == s_pidFirst[iTab + 1])
            iTab++;
        if (iTab >= 0 && iTab < s_cTabs)
            ShowWindow(hwnd, iTab == iUp ? SW_SHOWNA : SW_HIDE);
    }

    s_pfnShown(s_hwndDlg);
    SendMessageW(s_hwndDlg, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(s_hwndDlg, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void Tabs_Begin(HWND hwndDlg, int idTabs, const int *pidFirst, UINT cTabs, UINT idsFirst, void (*pfnShown)(HWND))
{
    TCITEMW item;
    UINT i;

    s_hwndDlg = hwndDlg;
    s_hwndTabs = GetDlgItem(hwndDlg, idTabs);
    s_pidFirst = pidFirst;
    s_cTabs = (int)cTabs;
    s_pfnShown = pfnShown;

    ZeroMemory(&item, sizeof(item));
    item.mask = TCIF_TEXT;
    for (i = 0; i < cTabs; i++)
    {
        item.pszText = (WCHAR *)Str_Load(idsFirst + i);
        SendMessageW(s_hwndTabs, TCM_INSERTITEMW, i, (LPARAM)&item);
    }

    Show(0);
}

void Tabs_End(void)
{
    s_hwndDlg = NULL;
}

BOOL Tabs_IsUp(int idControl)
{
    return GetTab(GetDlgItem(s_hwndDlg, idControl)) == s_iUp;
}

/* This way the control sends no notification. */
static void Choose(int iTab)
{
    TabCtrl_SetCurSel(s_hwndTabs, iTab);
    Show(iTab);
}

void Tabs_GoTo(int idControl)
{
    HWND hwnd = GetDlgItem(s_hwndDlg, idControl);
    int iTab = GetTab(hwnd);

    if (iTab >= 0 && iTab < s_cTabs && iTab != s_iUp)
        Choose(iTab);
    SendMessageW(s_hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwnd, TRUE);
}

BOOL Tabs_OnNotify(const NMHDR *pnm)
{
    if (s_hwndDlg == NULL || pnm->hwndFrom != s_hwndTabs || pnm->code != TCN_SELCHANGE)
        return FALSE;

    Show(TabCtrl_GetCurSel(s_hwndTabs));
    return TRUE;
}

BOOL Tabs_ProcessMessage(const MSG *pmsg)
{
    BOOL fBack;
    int iTab;

    if (s_hwndDlg == NULL || pmsg->message != WM_KEYDOWN || GetKeyState(VK_CONTROL) >= 0 ||
        !IsChild(s_hwndDlg, pmsg->hwnd))
        return FALSE;

    if (pmsg->wParam == VK_TAB)
        fBack = GetKeyState(VK_SHIFT) < 0;
    else if (pmsg->wParam == VK_PRIOR || pmsg->wParam == VK_NEXT)
        fBack = pmsg->wParam == VK_PRIOR;
    else
        return FALSE;

    /* The keyboard may not stay on what is hidden next. The tab is chosen before, or the old one is read as well. */
    iTab = (s_iUp + (fBack ? s_cTabs - 1 : 1)) % s_cTabs;
    TabCtrl_SetCurSel(s_hwndTabs, iTab);
    SendMessageW(s_hwndDlg, WM_NEXTDLGCTL, (WPARAM)s_hwndTabs, TRUE);
    Show(iTab);
    return TRUE;
}
