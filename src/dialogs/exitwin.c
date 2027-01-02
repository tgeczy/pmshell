/*
 * EXITWIN.C
 *   The Exit Windows dialog.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exitwin.h"
#include "exitbuttons.h"
#include "desks.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"

/* The choices in the order they are listed. The letters are those of Windows' own menus. */
static const struct {
    int   nHow;     /* EXITWIN_* */
    UINT  ids;
    UINT  idsButton;
    WCHAR chKey;
} c_aChoices[] = {
    { EXITWIN_SHUTDOWN,      IDS_EXIT_SHUTDOWN,      IDS_EXIT_TURNOFF,       L'U' },
    { EXITWIN_RESTART,       IDS_EXIT_RESTART,       IDS_EXIT_RESTART,       L'R' },
    { EXITWIN_UPDATEOFF,     IDS_EXIT_UPDATEOFF,     IDS_EXIT_UPDATETURNOFF, L'P' },
    { EXITWIN_UPDATERESTART, IDS_EXIT_UPDATERESTART, IDS_EXIT_UPDATERESTART, L'D' },
    { EXITWIN_SIGNOUT,       IDS_EXIT_SIGNOUT,       IDS_EXIT_SIGNOUT,       L'I' },
    { EXITWIN_LOCK,          IDS_EXIT_LOCK,          IDS_EXIT_LOCK,          L'L' },
    { EXITWIN_SLEEP,         IDS_EXIT_SLEEP,         IDS_EXIT_STANDBY,       L'S' },
    { EXITWIN_HIBERNATE,     IDS_EXIT_HIBERNATE,     IDS_EXIT_HIBERNATE,     L'H' },
};

BOOL ExitWin_GetName(int nHow, BOOL fButton, WCHAR *pszOut, UINT cchOut)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aChoices) && c_aChoices[i].nHow != nHow; i++)
        ;
    if (i == ARRAYSIZE(c_aChoices) || !g_sysint.CanLeaveWindows(nHow))
        return FALSE;

    Str_Underline(pszOut, cchOut, Str_Load(fButton ? c_aChoices[i].idsButton : c_aChoices[i].ids),
        c_aChoices[i].chKey);
    return TRUE;
}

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

#define DM_LEFT     (WM_APP + 30)

void ExitWin_CloseBehind(HWND hwndDlg, UINT uMsg, WPARAM wParam)
{
    /* Another thread of PMShell may have the window that is active now; who it is can be seen only when that is done. */
    if (uMsg == WM_ACTIVATEAPP && !wParam)
        PostMessageW(hwndDlg, DM_LEFT, 0, 0);
    else if (uMsg == DM_LEFT && !g_sysint.IsInFront())
        EndDialog(hwndDlg, EXITWIN_NOTHING);
}

/* Ends with the EXITWIN_* that was chosen, or with EXITWIN_NOTHING. */
static INT_PTR CALLBACK ExitWinDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_EXITCHOICES);
    LRESULT iEntry;

    (void)lParam;
    ExitWin_CloseBehind(hwndDlg, uMsg, wParam);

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
    if (nHow != EXITWIN_LOCK && nHow != EXITWIN_SLEEP && nHow != EXITWIN_HIBERNATE)
        Desks_ShowAll();

    if (!g_sysint.LeaveWindows(nHow))
        Msg_Show(hwndOwner, IDS_EXITFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
}

static INT_PTR AskWithButtons(HWND hwndOwner)
{
    int anHow[ARRAYSIZE(c_aChoices)];
    UINT i, c = 0;

    for (i = 0; i < ARRAYSIZE(c_aChoices); i++)
        if (g_sysint.CanLeaveWindows(c_aChoices[i].nHow))
            anHow[c++] = c_aChoices[i].nHow;

    return ExitButtons_Ask(hwndOwner, anHow, c);
}

void ExitWin_Ask(HWND hwndOwner)
{
    static BOOL s_fOpen;
    INT_PTR nHow;

    /* Asked for once more while the question stands. */
    if (s_fOpen)
    {
        SetForegroundWindow(GetLastActivePopup(hwndOwner));
        return;
    }

    s_fOpen = TRUE;
    nHow = g_settings.nExitLook == EXITLOOK_BUTTONS ? AskWithButtons(hwndOwner) :
        DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_EXITWIN), hwndOwner, ExitWinDlgProc, 0);
    s_fOpen = FALSE;

    /* 0 and -1 are how a dialog says that it could not be shown at all. */
    if (nHow > EXITWIN_NOTHING)
        ExitWin_Leave(hwndOwner, (int)nHow);
}
