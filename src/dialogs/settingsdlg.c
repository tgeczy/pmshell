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
#include "crash.h"
#include "frame.h"
#include "grouporder.h"
#include "hotkeys.h"
#include "logon.h"
#include "places.h"
#include "settings.h"
#include "sysint.h"
#include "update.h"
#include "util.h"
#include "workspace.h"

/* The check boxes and what each one stands for. */
static const struct {
    int   idControl;
    BOOL *pfSetting;
} c_aChecks[] = {
    { IDC_MINONRUN,   &g_settings.fMinOnRun },
    { IDC_SAVEONEXIT, &g_settings.fSaveOnExit },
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
    { IDC_UPDATEHOURS, &g_settings.nUpdateHours, 4 },
    { IDC_MENUGROUPS,  &g_settings.nMenuGroups,  3 },   /* MENUGROUPS_MAX */
};

/* The lists; each has its strings from ids on, in the order of the values. */
static const struct {
    int  idControl;
    int *pnSetting;
    UINT ids;
    UINT cEntries;
} c_aLists[] = {
    { IDC_WINKEY,        &g_settings.nWinKey,           IDS_WINKEY_NOTHING, WINKEY_FIND + 1 },
    { IDC_FOLDERS,       &g_settings.fFoldersInExplorer, IDS_FOLDERS_FILEMANAGER, 2 },
    { IDC_EXPLORERSTART, &g_settings.nExplorerStart,    IDS_START_THISPC,   EXPLORER_FOLDER + 1 },
    { IDC_FILEMANSTART,  &g_settings.nFileManagerStart, IDS_FMSTART_DRIVES, FILEMAN_FOLDER + 1 },
};

/* The Windows Apps group was not there before, and is to be opened when the dialog has closed. */
static BOOL s_fNewApps;

/* A new version has been put in the place of this one. */
#define RESULT_RESTART  2

static int GetChoice(HWND hwndDlg, int idList)
{
    return (int)SendDlgItemMessageW(hwndDlg, idList, CB_GETCURSEL, 0, 0);
}

static BOOL IsExplorerChosen(HWND hwndDlg)
{
    return GetChoice(hwndDlg, IDC_FOLDERS) == 1;
}

static BOOL IsStartFolderChosen(HWND hwndDlg)
{
    return IsExplorerChosen(hwndDlg) ?
        GetChoice(hwndDlg, IDC_EXPLORERSTART) == EXPLORER_FOLDER :
        GetChoice(hwndDlg, IDC_FILEMANSTART) == FILEMAN_FOLDER;
}

static BOOL WasStartFolderChosen(void)
{
    return g_settings.fFoldersInExplorer ?
        g_settings.nExplorerStart == EXPLORER_FOLDER :
        g_settings.nFileManagerStart == FILEMAN_FOLDER;
}

static void ShowControl(HWND hwndDlg, int id, BOOL fShow)
{
    ShowWindow(GetDlgItem(hwndDlg, id), fShow ? SW_SHOWNA : SW_HIDE);
}

/* Windows+E: where the one starts that opens the folders, and which folder if one is chosen. */
static void ShowStart(HWND hwndDlg)
{
    static const int s_aidFolder[] = { IDC_STARTFOLDERLABEL, IDC_STARTFOLDER, IDC_STARTBROWSE };
    BOOL fExplorer = IsExplorerChosen(hwndDlg);
    UINT i;

    ShowControl(hwndDlg, IDC_EXPLORERSTARTLABEL, fExplorer);
    ShowControl(hwndDlg, IDC_EXPLORERSTART, fExplorer);
    ShowControl(hwndDlg, IDC_FILEMANSTARTLABEL, !fExplorer);
    ShowControl(hwndDlg, IDC_FILEMANSTART, !fExplorer);
    for (i = 0; i < ARRAYSIZE(s_aidFolder); i++)
        ShowControl(hwndDlg, s_aidFolder[i], IsStartFolderChosen(hwndDlg));
}

static void FillLists(HWND hwndDlg)
{
    WCHAR szName[MAX_PATH];
    UINT i, iEntry;

    for (i = 0; i < ARRAYSIZE(c_aLists); i++)
    {
        for (iEntry = 0; iEntry < c_aLists[i].cEntries; iEntry++)
        {
            Str_Copy(szName, ARRAYSIZE(szName), Str_Load(c_aLists[i].ids + iEntry));

            /* It is called what this Windows calls it. */
            if (c_aLists[i].ids + iEntry == IDS_START_THISPC)
                Places_GetName(PLACE_THISPC, szName, ARRAYSIZE(szName));
            SendDlgItemMessageW(hwndDlg, c_aLists[i].idControl, CB_ADDSTRING, 0, (LPARAM)szName);
        }
        SendDlgItemMessageW(hwndDlg, c_aLists[i].idControl, CB_SETCURSEL, (WPARAM)*c_aLists[i].pnSetting, 0);
    }

    SendDlgItemMessageW(hwndDlg, IDC_STARTFOLDER, EM_LIMITTEXT, MAX_PATH - 1, 0);
    SetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, g_settings.szStartFolder);
    ShowStart(hwndDlg);
}

static void BrowseForStart(HWND hwndDlg)
{
    WCHAR szFolder[MAX_PATH];

    GetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, szFolder, ARRAYSIZE(szFolder));
    if (g_sysint.BrowseForFolder(hwndDlg, Str_Load(IDS_CHOOSESTARTFOLDER), szFolder))
        SetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, szFolder);
}

/* A folder that is not there would be found out only by pressing Windows+E. One that was chosen before may be away for now. */
static BOOL ReadStartFolder(HWND hwndDlg, WCHAR *szFolder)
{
    Str_Copy(szFolder, MAX_PATH, g_settings.szStartFolder);
    if (!IsStartFolderChosen(hwndDlg))
        return TRUE;

    GetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, szFolder, MAX_PATH);
    PathUnquoteSpacesW(szFolder);
    if (WasStartFolderChosen() && lstrcmpiW(szFolder, g_settings.szStartFolder) == 0)
        return TRUE;

    if (PathIsRelativeW(szFolder) || !PathIsDirectoryW(szFolder))
    {
        Msg_Show(hwndDlg, IDS_NOSTARTFOLDER, szFolder, NULL, MB_OK | MB_ICONEXCLAMATION);
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_STARTFOLDER), TRUE);
        return FALSE;
    }

    return TRUE;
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

    FillLists(hwndDlg);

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

/* The Windows key serves one program. If another has it, says which, and leaves the key alone. */
static BOOL MayTakeWinKey(HWND hwndDlg)
{
    WCHAR szHolder[64];

    if (g_settings.nWinKey != WINKEY_NOTHING || GetChoice(hwndDlg, IDC_WINKEY) == WINKEY_NOTHING ||
        !g_sysint.GetWinKeyHolder(szHolder, ARRAYSIZE(szHolder)))
        return TRUE;

    Msg_Show(hwndDlg, IDS_WINKEYHELD, szHolder, NULL, MB_OK | MB_ICONEXCLAMATION);
    SendDlgItemMessageW(hwndDlg, IDC_WINKEY, CB_SETCURSEL, WINKEY_NOTHING, 0);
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
    WCHAR szStart[MAX_PATH];
    UINT i;

    if (!MayTakeWinKey(hwndDlg) || !ReadStartFolder(hwndDlg, szStart))
        return FALSE;

    if (choice != Logon_GetChoice())
    {
        if (!SetLogonChoice(hwndDlg, choice))
            return FALSE;
        Crash_SetChosen(Logon_GetChoice() == LOGON_SHELL);

        /* It may be the one that needs less. */
        choice = Logon_GetChoice();

        /* The Startup group has gained or lost an item. */
        fReload = TRUE;
    }

    for (i = 0; i < ARRAYSIZE(c_aChecks); i++)
        *c_aChecks[i].pfSetting = IsDlgButtonChecked(hwndDlg, c_aChecks[i].idControl) == BST_CHECKED;

    for (i = 0; i < ARRAYSIZE(c_aNumbers); i++)
        *c_aNumbers[i].pnSetting = (int)GetDlgItemInt(hwndDlg, c_aNumbers[i].idControl, NULL, FALSE);

    for (i = 0; i < ARRAYSIZE(c_aLists); i++)
        *c_aLists[i].pnSetting = GetChoice(hwndDlg, c_aLists[i].idControl);
    Str_Copy(g_settings.szStartFolder, ARRAYSIZE(g_settings.szStartFolder), szStart);

    g_settings.nGroupOrder = GROUPS_BYNAME;
    for (i = GROUPS_BYVISITS; i <= GROUPS_BYHAND; i++)
    {
        if (IsDlgButtonChecked(hwndDlg, IDC_ORDER_NAME + (int)i) == BST_CHECKED)
            g_settings.nGroupOrder = (int)i;
    }

    if (fReload || g_settings.fApps != fHadApps)
        Workspace_Reload(NULL, FALSE);
    s_fNewApps = g_settings.fApps && !fHadApps;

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
        case IDC_EXPLORERSTART:
        case IDC_FILEMANSTART:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ShowStart(hwndDlg);
            break;

        case IDC_STARTBROWSE:
            BrowseForStart(hwndDlg);
            return TRUE;

        case IDC_UPDATENOW:
            /* PMShell starts again: what was chosen here until now is not to be lost. */
            if (Update_Ask(hwndDlg, Apply))
                EndDialog(hwndDlg, RESULT_RESTART);
            return TRUE;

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

/*
 * It comes late in the alphabet, and the workspace shows the first groups
 * only: whoever ticked the box looked for it in vain. So it opens.
 */
static void ShowNewApps(void)
{
    PMGROUP *pg = Model_FindGroup(&g_model, APPS_REL);

    if (pg != NULL)
        Workspace_VisitGroup(pg);
}

BOOL SettingsDlg_Show(HWND hwndOwner)
{
    INT_PTR nResult;
    BOOL fApplied;

    s_fNewApps = FALSE;
    nResult = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_SETTINGS), hwndOwner, SettingsDlgProc, 0);
    fApplied = nResult == TRUE;
    if (nResult == RESULT_RESTART)
        Frame_Restart();
    if (fApplied && s_fNewApps)
        ShowNewApps();
    return fApplied;
}
