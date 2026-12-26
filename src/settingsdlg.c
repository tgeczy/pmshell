/*
 * SETTINGSDLG.C
 *   The Settings dialog, F3.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "settingsdlg.h"
#include "logon.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"

/* The check boxes and what each one stands for. */
static const struct {
    int   idControl;
    BOOL *pfSetting;
} c_aChecks[] = {
    { IDC_MINONRUN,   &g_settings.fMinOnRun },
    { IDC_SAVEONEXIT, &g_settings.fSaveOnExit },
};

/* The radio buttons, in the order of LOGONCHOICE. */
#define IDC_LOGON_FIRST     IDC_LOGON_EXPLORER
#define IDC_LOGON_LAST      IDC_LOGON_PMSHELL

static LOGONCHOICE ReadLogonChoice(HWND hwndDlg)
{
    int id = IDC_LOGON_FIRST;

    while (id < IDC_LOGON_LAST && !IsDlgButtonChecked(hwndDlg, id))
        id++;

    return (LOGONCHOICE)(id - IDC_LOGON_FIRST);
}

static void Fill(HWND hwndDlg)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aChecks); i++)
        CheckDlgButton(hwndDlg, c_aChecks[i].idControl, *c_aChecks[i].pfSetting ? BST_CHECKED : BST_UNCHECKED);

    CheckRadioButton(hwndDlg, IDC_LOGON_FIRST, IDC_LOGON_LAST, IDC_LOGON_FIRST + (int)Logon_GetChoice());
}

/* FALSE if something could not be done; the user has been told and may try again. */
static BOOL Apply(HWND hwndDlg)
{
    LOGONCHOICE choice = ReadLogonChoice(hwndDlg);
    UINT i;

    if (choice != Logon_GetChoice())
    {
        if (!Logon_SetChoice(choice))
        {
            Msg_Show(hwndDlg, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
            return FALSE;
        }

        /* The Startup group has gained or lost an item. */
        Workspace_Reload(NULL);
    }

    for (i = 0; i < ARRAYSIZE(c_aChecks); i++)
        *c_aChecks[i].pfSetting = IsDlgButtonChecked(hwndDlg, c_aChecks[i].idControl) == BST_CHECKED;

    Settings_SaveOptions();
    return TRUE;
}

static INT_PTR CALLBACK SettingsDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        Fill(hwndDlg);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDOK:
            if (Apply(hwndDlg))
                EndDialog(hwndDlg, TRUE);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

BOOL SettingsDlg_Show(HWND hwndOwner)
{
    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_SETTINGS), hwndOwner, SettingsDlgProc, 0) == TRUE;
}
