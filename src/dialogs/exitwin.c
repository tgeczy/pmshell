/*
 * EXITWIN.C
 *   The Exit Windows dialog.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exitwin.h"
#include "desks.h"
#include "sysint.h"
#include "util.h"

/* The choices in the order they are listed. */
static const struct {
    int  nHow;      /* EXITWIN_* */
    UINT ids;
} c_aChoices[] = {
    { EXITWIN_SHUTDOWN,  IDS_EXIT_SHUTDOWN },
    { EXITWIN_RESTART,   IDS_EXIT_RESTART },
    { EXITWIN_SIGNOUT,   IDS_EXIT_SIGNOUT },
    { EXITWIN_LOCK,      IDS_EXIT_LOCK },
    { EXITWIN_SLEEP,     IDS_EXIT_SLEEP },
    { EXITWIN_HIBERNATE, IDS_EXIT_HIBERNATE },
};

/* What this computer cannot do is not offered. */
static void FillChoices(HWND hwndList)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aChoices); i++)
    {
        LRESULT iEntry;

        if (!g_sysint.CanLeaveWindows(c_aChoices[i].nHow))
            continue;

        iEntry = SendMessageW(hwndList, LB_ADDSTRING, 0, (LPARAM)Str_Load(c_aChoices[i].ids));
        if (iEntry >= 0)
            SendMessageW(hwndList, LB_SETITEMDATA, (WPARAM)iEntry, c_aChoices[i].nHow);
    }

    SendMessageW(hwndList, LB_SETCURSEL, 0, 0);
}

/* Ends with the EXITWIN_* that was chosen, or with EXITWIN_NOTHING. */
static INT_PTR CALLBACK ExitWinDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_EXITCHOICES);
    LRESULT iEntry;

    (void)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        FillChoices(hwndList);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_EXITCHOICES:
            if (HIWORD(wParam) != LBN_DBLCLK)
                break;
            /* A double click on a choice is the same as OK. */
            /* fall through */

        case IDOK:
            iEntry = SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
            if (iEntry >= 0)
                EndDialog(hwndDlg, SendMessageW(hwndList, LB_GETITEMDATA, (WPARAM)iEntry, 0));
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, EXITWIN_NOTHING);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

void ExitWin_Leave(HWND hwndOwner, int nHow)
{
    /* A program may ask whether to save, and has to be seen for that. */
    if (nHow == EXITWIN_SHUTDOWN || nHow == EXITWIN_RESTART || nHow == EXITWIN_SIGNOUT)
        Desks_ShowAll();

    if (!g_sysint.LeaveWindows(nHow))
        Msg_Show(hwndOwner, IDS_EXITFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
}

void ExitWin_Ask(HWND hwndOwner)
{
    INT_PTR nHow = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_EXITWIN), hwndOwner, ExitWinDlgProc, 0);

    /* 0 and -1 are how a dialog says that it could not be shown at all. */
    if (nHow > EXITWIN_NOTHING)
        ExitWin_Leave(hwndOwner, (int)nHow);
}
