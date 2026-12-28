/*
 * SCREENSDLG.C
 *   The list on Windows+P.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "screensdlg.h"
#include "screens.h"
#include "sysint.h"
#include "util.h"

/* The dialog, while it is open. */
static HWND s_hwndDlg;

static void OnInit(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_SCREENS);
    WCHAR szEntry[128];
    int nNow = g_sysint.GetScreens();
    int i;

    for (i = 0; i < SCREENS_CHOICES; i++)
    {
        const WCHAR *pszName = Str_Load(IDS_SCREENS_FIRST + (UINT)i);

        if (i == nNow)
            wnsprintfW(szEntry, ARRAYSIZE(szEntry), Str_Load(IDS_GROUPCURRENT), pszName);
        else
            Str_Copy(szEntry, ARRAYSIZE(szEntry), pszName);
        ListBox_AddString(hwndList, szEntry);
    }

    ListBox_SetCurSel(hwndList, max(nNow, 0));
    s_hwndDlg = hwndDlg;
    SetForegroundWindow(hwndDlg);
}

static INT_PTR CALLBACK ScreensDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        OnInit(hwndDlg);
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || (LOWORD(wParam) == IDC_SCREENS && HIWORD(wParam) == LBN_DBLCLK))
        {
            EndDialog(hwndDlg, ListBox_GetCurSel(GetDlgItem(hwndDlg, IDC_SCREENS)));
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hwndDlg, -1);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        s_hwndDlg = NULL;
        break;
    }

    return FALSE;
}

/* With a key, so that a screen reader hears of it. */
static void GoOn(HWND hwndList)
{
    BOOL fLast = ListBox_GetCurSel(hwndList) == ListBox_GetCount(hwndList) - 1;

    SetForegroundWindow(s_hwndDlg);
    SendMessageW(s_hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    SendMessageW(hwndList, WM_KEYDOWN, fLast ? VK_HOME : VK_DOWN, 0);
}

void ScreensDlg_Show(void)
{
    INT_PTR nChoice;

    if (s_hwndDlg != NULL)
    {
        GoOn(GetDlgItem(s_hwndDlg, IDC_SCREENS));
        return;
    }

    /* No owner: with PMShell minimized the list would be hidden too. */
    nChoice = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_SCREENS), NULL, ScreensDlgProc, 0);
    if (nChoice >= 0 && !g_sysint.SetScreens((int)nChoice))
        g_sysint.ShowMessage(NULL, Str_Load(IDS_SCREENSFAIL), Str_Load(IDS_APPTITLE), MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
}
