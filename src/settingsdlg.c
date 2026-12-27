/*
 * SETTINGSDLG.C
 *   The Settings dialog, F3.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "settingsdlg.h"
#include "apps.h"
#include "grouporder.h"
#include "hotkeys.h"
#include "logon.h"
#include "places.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

/* The check boxes and what each one stands for. */
static const struct {
    int   idControl;
    BOOL *pfSetting;
} c_aChecks[] = {
    { IDC_MINONRUN,   &g_settings.fMinOnRun },
    { IDC_SAVEONEXIT, &g_settings.fSaveOnExit },
    { IDC_WINKEY,     &g_settings.fWinKey },
    { IDC_APPS,       &g_settings.fApps },
    { IDC_OWNWINDOWS, &g_settings.fOwnWindows },
};

/* The boxes a number is typed in. */
static const struct {
    int  idControl;
    int *pnSetting;
    int  cDigits;
} c_aNumbers[] = {
    { IDC_NOTEMINUTES, &g_settings.nNoteMinutes, 4 },
    { IDC_MENUGROUPS,  &g_settings.nMenuGroups,  3 },   /* MENUGROUPS_MAX */
};

/* What opens folders, in the order of the list and of the strings from IDS_FOLDERS_FILEMANAGER on. */
#define FOLDERS_FILEMANAGER 0
#define FOLDERS_EXPLORER    1

static BOOL IsExplorerChosen(HWND hwndDlg)
{
    return SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_GETCURSEL, 0, 0) == FOLDERS_EXPLORER;
}

/* Where Explorer starts matters only if it opens the folders. */
static void ShowExplorerStart(HWND hwndDlg)
{
    int nShow = IsExplorerChosen(hwndDlg) ? SW_SHOWNA : SW_HIDE;

    ShowWindow(GetDlgItem(hwndDlg, IDC_EXPLORERSTARTLABEL), nShow);
    ShowWindow(GetDlgItem(hwndDlg, IDC_EXPLORERSTART), nShow);
}

/* In the order of EXPLORER_. The first is called what this Windows calls it. */
static void FillExplorerStart(HWND hwndDlg)
{
    WCHAR szName[MAX_PATH];

    if (!Places_GetName(PLACE_THISPC, szName, ARRAYSIZE(szName)))
        Str_Copy(szName, ARRAYSIZE(szName), Str_Load(IDS_START_THISPC));
    SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_ADDSTRING, 0, (LPARAM)szName);
    SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_ADDSTRING, 0, (LPARAM)Str_Load(IDS_START_USERFOLDER));
    SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_SETCURSEL, (WPARAM)g_settings.nExplorerStart, 0);
}

/* The radio buttons, in the order of LOGONCHOICE. */
#define IDC_LOGON_FIRST     IDC_LOGON_EXPLORER
#define IDC_LOGON_LAST      IDC_LOGON_SHELL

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

    for (i = 0; i < ARRAYSIZE(c_aNumbers); i++)
    {
        SendDlgItemMessageW(hwndDlg, c_aNumbers[i].idControl, EM_LIMITTEXT, (WPARAM)c_aNumbers[i].cDigits, 0);
        SetDlgItemInt(hwndDlg, c_aNumbers[i].idControl, (UINT)*c_aNumbers[i].pnSetting, FALSE);
    }

    for (i = FOLDERS_FILEMANAGER; i <= FOLDERS_EXPLORER; i++)
        SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_ADDSTRING, 0, (LPARAM)Str_Load(IDS_FOLDERS_FILEMANAGER + i));
    SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_SETCURSEL,
        g_settings.fFoldersInExplorer ? FOLDERS_EXPLORER : FOLDERS_FILEMANAGER, 0);
    FillExplorerStart(hwndDlg);
    ShowExplorerStart(hwndDlg);

    CheckRadioButton(hwndDlg, IDC_ORDER_NAME, IDC_ORDER_OWN, IDC_ORDER_NAME + g_settings.nGroupOrder);
    CheckRadioButton(hwndDlg, IDC_LOGON_FIRST, IDC_LOGON_LAST, IDC_LOGON_FIRST + (int)Logon_GetChoice());
    EnableWindow(GetDlgItem(hwndDlg, IDC_LOGON_SHELL), Logon_CanBeShell());

    /* Older versions of Windows have no apps. The box keeps its value, hidden or not. */
    if (!Apps_CanOpen())
    {
        EnableWindow(GetDlgItem(hwndDlg, IDC_APPS), FALSE);
        ShowWindow(GetDlgItem(hwndDlg, IDC_APPS), SW_HIDE);
    }
}

/* PMShell in place of Explorer: says what will happen, and how to get back. */
static BOOL MaySetShell(HWND hwndDlg)
{
    if (!Logon_IsOnFixedDrive())
    {
        Msg_Show(hwndDlg, IDS_SHELLDRIVE, NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    return Msg_Show(hwndDlg, IDS_SHELLCONFIRM, NULL, NULL, MB_OKCANCEL | MB_ICONINFORMATION) == IDOK;
}

/* A choice that is refused falls back to the one that needs the least. */
static BOOL SetLogonChoice(HWND hwndDlg, LOGONCHOICE choice)
{
    if (choice == LOGON_SHELL && !MaySetShell(hwndDlg))
        return FALSE;

    if (Logon_SetChoice(choice))
        return TRUE;

    if (choice == LOGON_SHELL && Logon_SetChoice(LOGON_PMSHELL))
    {
        Msg_Show(hwndDlg, IDS_SHELLFALLBACK, NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }

    Msg_Show(hwndDlg, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
    return FALSE;
}

/* The Windows key serves one program. If another has it, says which, and unticks the box. */
static BOOL MayTakeWinKey(HWND hwndDlg)
{
    WCHAR szHolder[64];

    if (g_settings.fWinKey || IsDlgButtonChecked(hwndDlg, IDC_WINKEY) != BST_CHECKED ||
        !g_sysint.GetWinKeyHolder(szHolder, ARRAYSIZE(szHolder)))
        return TRUE;

    Msg_Show(hwndDlg, IDS_WINKEYHELD, szHolder, NULL, MB_OK | MB_ICONEXCLAMATION);
    CheckDlgButton(hwndDlg, IDC_WINKEY, BST_UNCHECKED);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_WINKEY), TRUE);
    return FALSE;
}

/* FALSE if something could not be done; the user has been told and may try again. */
static BOOL Apply(HWND hwndDlg)
{
    LOGONCHOICE choice = ReadLogonChoice(hwndDlg);
    BOOL fHadApps = g_settings.fApps;
    BOOL fHadExplorer = g_settings.fFoldersInExplorer;
    BOOL fReload = FALSE;
    UINT i;

    if (!MayTakeWinKey(hwndDlg))
        return FALSE;

    if (choice != Logon_GetChoice())
    {
        if (!SetLogonChoice(hwndDlg, choice))
            return FALSE;

        /* The Startup group has gained or lost an item. */
        fReload = TRUE;
    }

    for (i = 0; i < ARRAYSIZE(c_aChecks); i++)
        *c_aChecks[i].pfSetting = IsDlgButtonChecked(hwndDlg, c_aChecks[i].idControl) == BST_CHECKED;

    for (i = 0; i < ARRAYSIZE(c_aNumbers); i++)
        *c_aNumbers[i].pnSetting = (int)GetDlgItemInt(hwndDlg, c_aNumbers[i].idControl, NULL, FALSE);

    g_settings.fFoldersInExplorer = IsExplorerChosen(hwndDlg);
    g_settings.nExplorerStart = (int)SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_GETCURSEL, 0, 0);
    g_settings.nGroupOrder = GROUPS_BYNAME;
    for (i = GROUPS_BYVISITS; i <= GROUPS_BYHAND; i++)
    {
        if (IsDlgButtonChecked(hwndDlg, IDC_ORDER_NAME + (int)i) == BST_CHECKED)
            g_settings.nGroupOrder = (int)i;
    }

    if (fReload || g_settings.fApps != fHadApps)
        Workspace_Reload(NULL, FALSE);

    /* A new choice for the sign-in has given the folders back. */
    if ((fReload || g_settings.fFoldersInExplorer != fHadExplorer) && g_sysint.IsShell() && choice == LOGON_SHELL)
        Logon_TakeFolders();

    HotKeys_UpdateWinKey();
    if (!Settings_SaveOptions())
        Settings_TellNotSaved(hwndDlg);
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
        case IDC_FOLDERS:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ShowExplorerStart(hwndDlg);
            break;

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
