/*
 * SETTINGSDLG.C
 *   The Settings dialog, F3.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "settingsdlg.h"
#include "desks.h"
#include "adminjob.h"
#include "backdrop.h"
#include "colordlg.h"
#include "apps.h"
#include "crash.h"
#include "frame.h"
#include "grouporder.h"
#include "hotkeys.h"
#include "logon.h"
#include "place.h"
#include "placedlg.h"
#include "places.h"
#include "search.h"
#include "settings.h"
#include "sysint.h"
#include "tabs.h"
#include "update.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"

/* The check boxes and what each one stands for. */
static const struct {
    int   idControl;
    BOOL *pfSetting;
} c_aChecks[] = {
    { IDC_MINONRUN,   &g_settings.fMinOnRun },
    { IDC_SAVEONEXIT, &g_settings.fSaveOnExit },
    { IDC_APPS,       &g_settings.fApps },
    { IDC_WORKSPACES, &g_settings.fWorkspaces },
    { IDC_NOTESOUND,  &g_settings.fNoteSound },
    { IDC_BACKGROUNDAPPS, &g_settings.fBackgroundApps },
    { IDC_OWNWINDOWS, &g_settings.fOwnWindows },
    { IDC_ADMIN,      &g_settings.fAdmin },
};

/* The boxes a number is typed in. */
static const struct {
    int  idControl;
    int *pnSetting;
    int  cDigits;
} c_aNumbers[] = {
    { IDC_NOTEMINUTES, &g_settings.nNoteMinutes, 4 },
    { IDC_UPDATEHOURS, &g_settings.nUpdateHours, 4 },
    { IDC_DESKSMOST,   &g_settings.nDesksMost,   2 },   /* DESKS_MAX */
    { IDC_MENUGROUPS,  &g_settings.nMenuGroups,  3 },   /* MENUGROUPS_MAX */
};

/* The lists; each has its strings from ids on, in the order of the values. */
static const struct {
    int  idControl;
    int *pnSetting;
    UINT ids;
    UINT cEntries;
} c_aLists[] = {
    { IDC_GROUPORDER,    &g_settings.nGroupOrder,       IDS_ORDER_NAME,     GROUPS_BYHAND + 1 },
    { IDC_STARTGROUPS,   &g_settings.nStartGroups,      IDS_START_LAST,     STARTGROUPS_COUNT },
    { IDC_WINKEY,        &g_settings.nWinKey,           IDS_WINKEY_NOTHING, WINKEY_FIND + 1 },
    { IDC_NETWORK,       &g_settings.nNetworkOpens,     IDS_NETWORK_LIST,   NETWORKOPENS_MENU + 1 },
    { IDC_VOLUME,        &g_settings.nVolumeOpens,      IDS_VOLUME_MIXER,   VOLUMEOPENS_COUNT },
    { IDC_DESKKEYS,      &g_settings.nDeskKeys,         IDS_DESKKEYS_NONE,  DESKKEYS_COUNT },
    { IDC_ALTTAB,        &g_settings.nAltTab,           IDS_ALTTAB_WINDOWS, ALTTAB_COUNT },
    { IDC_EXITLOOK,      &g_settings.nExitLook,         IDS_EXITLOOK_LIST,  EXITLOOK_COUNT },
    { IDC_FINDIN,        &g_settings.nFindIn,           IDS_FINDIN_ALL,     FINDIN_COUNT },
    { IDC_FOLDERS,       &g_settings.fFoldersInExplorer, IDS_FOLDERS_FILEMANAGER, 2 },
    { IDC_EXPLORERSTART, &g_settings.nExplorerStart,    IDS_START_THISPC,   EXPLORER_FOLDER + 1 },
    { IDC_FILEMANSTART,  &g_settings.nFileManagerStart, IDS_FMSTART_DRIVES, FILEMAN_FOLDER + 1 },
    { IDC_ICONSIZE,      &g_settings.nIconSize,         IDS_ICONSIZE_SMALL, ICONSIZE_COUNT },
    { IDC_BACKDROP,      &g_settings.nBackdrop,         IDS_BACKDROP_PLAIN, BACKDROP_COUNT },
};

/* The first control of each tab, and the first after them. */
static const int c_aidFirst[] =
    { IDC_MINONRUN, IDC_GROUPSFIRST, IDC_FILESFIRST, IDC_SHELLFIRST, IDC_LOGONFIRST, IDOK };

/* The Windows Apps group was not there before, and is to be opened when the dialog has closed. */
static BOOL s_fNewApps;

/* A new version has been put in the place of this one, or PMShell has moved, or is to have other rights. */
#define RESULT_RESTART  2
static BOOL s_fRestart;

/* PMShell was the shell of all accounts, and of this one too, when the dialog opened. */
static BOOL s_fWasForAll;

/* The colour behind the groups, until OK. */
static COLORREF s_crBackdrop;

/* The user has read what PMShell for all accounts means, and wants it. */
static BOOL s_fMayForAll;

static int GetChoice(HWND hwndDlg, int idList)
{
    HWND hwndList = GetDlgItem(hwndDlg, idList);

    return (int)SendMessageW(hwndList, CB_GETITEMDATA, (WPARAM)SendMessageW(hwndList, CB_GETCURSEL, 0, 0), 0);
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
    ShowWindow(GetDlgItem(hwndDlg, id), fShow && Tabs_IsUp(id) ? SW_SHOWNA : SW_HIDE);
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

/* A picture covers the colour. */
static void ShowBackdrop(HWND hwndDlg)
{
    BOOL fPicture = GetChoice(hwndDlg, IDC_BACKDROP) == BACKDROP_PICTURE;

    ShowControl(hwndDlg, IDC_BACKCOLOR, !fPicture);
    ShowControl(hwndDlg, IDC_BACKPICTURELABEL, fPicture);
    ShowControl(hwndDlg, IDC_BACKPICTURE, fPicture);
    ShowControl(hwndDlg, IDC_BACKBROWSE, fPicture);
}

/* The button says which colour it is. */
static void ShowBackColor(HWND hwndDlg)
{
    WCHAR szName[128], szButton[160];

    ColorDlg_GetName(s_crBackdrop, szName, ARRAYSIZE(szName));
    wnsprintfW(szButton, ARRAYSIZE(szButton), Str_Load(IDS_COLOR_BUTTON), szName);
    SetDlgItemTextW(hwndDlg, IDC_BACKCOLOR, szButton);
}

/* On each tab: what there is not always. */
static void OnTabShown(HWND hwndDlg)
{
    ShowStart(hwndDlg);
    ShowBackdrop(hwndDlg);

    /* Older versions of Windows have no apps. The box keeps its value, hidden or not. */
    ShowControl(hwndDlg, IDC_APPS, Apps_CanOpen());
    ShowControl(hwndDlg, IDC_BACKGROUNDAPPS, g_sysint.HasAppHost());
}

/* This Windows may have no list for Alt+Tab, or no way to open Settings. */
static BOOL IsOffered(UINT ids)
{
    if (ids == IDS_ALTTAB_WINDOWS)
        return g_sysint.HasSwitcher();
    if (ids == IDS_VOLUME_SETTINGS)
        return g_sysint.HasAppHost();
    return TRUE;
}

static void FillLists(HWND hwndDlg)
{
    WCHAR szName[MAX_PATH];
    LRESULT iAdded;
    UINT i, iEntry;

    for (i = 0; i < ARRAYSIZE(c_aLists); i++)
    {
        HWND hwndList = GetDlgItem(hwndDlg, c_aLists[i].idControl);

        for (iEntry = 0; iEntry < c_aLists[i].cEntries; iEntry++)
        {
            if (!IsOffered(c_aLists[i].ids + iEntry))
                continue;

            Str_Copy(szName, ARRAYSIZE(szName), Str_Load(c_aLists[i].ids + iEntry));

            /* It is called what this Windows calls it. */
            if (c_aLists[i].ids + iEntry == IDS_START_THISPC)
                Places_GetName(PLACE_THISPC, szName, ARRAYSIZE(szName));
            iAdded = SendMessageW(hwndList, CB_ADDSTRING, 0, (LPARAM)szName);
            SendMessageW(hwndList, CB_SETITEMDATA, (WPARAM)iAdded, (LPARAM)iEntry);
            if (iAdded == 0 || (int)iEntry == *c_aLists[i].pnSetting)
                SendMessageW(hwndList, CB_SETCURSEL, (WPARAM)iAdded, 0);
        }
    }

    SendDlgItemMessageW(hwndDlg, IDC_STARTFOLDER, EM_LIMITTEXT, MAX_PATH - 1, 0);
    SetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, g_settings.szStartFolder);

    SendDlgItemMessageW(hwndDlg, IDC_BACKPICTURE, EM_LIMITTEXT, MAX_PATH - 1, 0);
    SetDlgItemTextW(hwndDlg, IDC_BACKPICTURE, g_settings.szBackPicture);
    s_crBackdrop = g_settings.crBackdrop;
    ShowBackColor(hwndDlg);
}

static void AskBackColor(HWND hwndDlg)
{
    if (ColorDlg_Ask(hwndDlg, Str_Load(IDS_COLOR_BACKTITLE), BACKDROP_COLOR, &s_crBackdrop))
        ShowBackColor(hwndDlg);
}

static void BrowseForPicture(HWND hwndDlg)
{
    WCHAR szFile[MAX_PATH] = L"";

    if (g_sysint.PickPicture(hwndDlg, szFile))
        SetDlgItemTextW(hwndDlg, IDC_BACKPICTURE, szFile);
}

/* One that cannot be shown would leave a plain colour, and nobody would know why. One from before may be away for now. */
static BOOL ReadPicture(HWND hwndDlg, WCHAR *szFile)
{
    Str_Copy(szFile, MAX_PATH, g_settings.szBackPicture);
    if (GetChoice(hwndDlg, IDC_BACKDROP) != BACKDROP_PICTURE)
        return TRUE;

    GetDlgItemTextW(hwndDlg, IDC_BACKPICTURE, szFile, MAX_PATH);
    PathUnquoteSpacesW(szFile);
    if (g_settings.nBackdrop == BACKDROP_PICTURE && lstrcmpiW(szFile, g_settings.szBackPicture) == 0)
        return TRUE;
    if (!PathIsRelativeW(szFile) && Backdrop_CanShow(szFile))
        return TRUE;

    Msg_Show(hwndDlg, IDS_BACK_NOPICTURE, szFile, NULL, MB_OK | MB_ICONEXCLAMATION);
    Tabs_GoTo(IDC_BACKPICTURE);
    return FALSE;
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

    /* Typed for the one that does not open the folders now: kept for when it does, if it is one. */
    if (!IsStartFolderChosen(hwndDlg))
    {
        WCHAR szTyped[MAX_PATH];

        GetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, szTyped, ARRAYSIZE(szTyped));
        PathUnquoteSpacesW(szTyped);
        if (!PathIsRelativeW(szTyped) && PathIsDirectoryW(szTyped))
            Str_Copy(szFolder, MAX_PATH, szTyped);
        return TRUE;
    }

    GetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, szFolder, MAX_PATH);
    PathUnquoteSpacesW(szFolder);
    if (WasStartFolderChosen() && lstrcmpiW(szFolder, g_settings.szStartFolder) == 0)
        return TRUE;

    if (PathIsRelativeW(szFolder) || !PathIsDirectoryW(szFolder))
    {
        Msg_Show(hwndDlg, IDS_NOSTARTFOLDER, szFolder, NULL, MB_OK | MB_ICONEXCLAMATION);
        Tabs_GoTo(IDC_STARTFOLDER);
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

static BOOL IsShellForAll(void)
{
    WCHAR szCommand[MAX_PATH + 16];

    return g_sysint.GetShellForAll(szCommand, ARRAYSIZE(szCommand));
}

/* "For all users" goes with PMShell in place of Explorer, and with Explorer if it takes that back. */
static void ShowForAll(HWND hwndDlg)
{
    LOGONCHOICE choice = ReadLogonChoice(hwndDlg);

    EnableWindow(GetDlgItem(hwndDlg, IDC_FORALL), g_sysint.GetRights() != RIGHTS_NONE &&
        (choice == LOGON_SHELL || (choice == LOGON_EXPLORER && IsShellForAll())));
}

static BOOL MayBeForAll(HWND hwndDlg)
{
    if (!s_fMayForAll)
        s_fMayForAll = Msg_Show(hwndDlg, IDS_SHELLCONFIRMALL, NULL, NULL, MB_OKCANCEL | MB_ICONINFORMATION) == IDOK;
    return s_fMayForAll;
}

static BOOL MayBeAdmin(HWND hwndDlg)
{
    return Msg_Show(hwndDlg, IDS_ADMINCONFIRM, NULL, NULL, MB_OKCANCEL | MB_ICONEXCLAMATION) == IDOK;
}

/* A box that reaches far is checked only once the user has said yes to what it does. */
static void AskFirst(HWND hwndDlg, int idBox, BOOL (*pfnMay)(HWND))
{
    if (IsDlgButtonChecked(hwndDlg, idBox) != BST_CHECKED)
        return;

    CheckDlgButton(hwndDlg, idBox, BST_UNCHECKED);
    if (pfnMay(hwndDlg))
        CheckDlgButton(hwndDlg, idBox, BST_CHECKED);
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

    CheckRadioButton(hwndDlg, IDC_LOGON_FIRST, IDC_LOGON_LAST, IDC_LOGON_FIRST + (int)Logon_GetChoice());
    EnableWindow(GetDlgItem(hwndDlg, IDC_LOGON_SHELL), Logon_CanBeShell());

    /* The rights of another account would come with its settings and its Start Menu. */
    EnableWindow(GetDlgItem(hwndDlg, IDC_ADMIN), g_sysint.GetRights() != RIGHTS_NONE);

    /* It did not work at the last start, and is set up again by checking it. */
    if (g_sysint.GetRights() == RIGHTS_ONREQUEST)
        CheckDlgButton(hwndDlg, IDC_ADMIN, BST_UNCHECKED);
    s_fWasForAll = IsShellForAll() && Logon_GetChoice() == LOGON_SHELL;
    CheckDlgButton(hwndDlg, IDC_FORALL, s_fWasForAll ? BST_CHECKED : BST_UNCHECKED);
    ShowForAll(hwndDlg);
    EnableWindow(GetDlgItem(hwndDlg, IDC_APPS), Apps_CanOpen());

    Tabs_Begin(hwndDlg, IDC_SETTINGSTABS, c_aidFirst, ARRAYSIZE(c_aidFirst) - 1, IDS_TAB_GENERAL, OnTabShown);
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

enum { FORALL_ASITIS, FORALL_PMSHELL, FORALL_EXPLORER };

static int GetChangeForAll(HWND hwndDlg, LOGONCHOICE choice)
{
    BOOL fChecked = IsDlgButtonChecked(hwndDlg, IDC_FORALL) == BST_CHECKED;

    /* What one cannot change here has not been changed: it may have been set up from another account. */
    if (g_sysint.GetRights() == RIGHTS_NONE)
        return FORALL_ASITIS;
    if (!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_FORALL)))
        fChecked = FALSE;

    if (choice == LOGON_SHELL && fChecked != s_fWasForAll)
        return fChecked ? FORALL_PMSHELL : FORALL_EXPLORER;
    if (choice == LOGON_EXPLORER && fChecked)
        return FORALL_EXPLORER;
    return FORALL_ASITIS;
}

/* The other accounts first: what is chosen for this one is written last. */
static BOOL SetForAll(HWND hwndDlg, int nChange, LOGONCHOICE choice)
{
    WCHAR szOwn[MAX_PATH], szFolder[MAX_PATH];
    DWORD dwResult;

    szFolder[0] = L'\0';
    if (nChange == FORALL_PMSHELL)
    {
        Place_Get(szOwn, ARRAYSIZE(szOwn));
        Str_Copy(szFolder, ARRAYSIZE(szFolder), szOwn);
        if (!Place_IsForAll(szFolder) && !PlaceDlg_Ask(hwndDlg, szFolder))
            return FALSE;

        /* It may have been checked while it was about Explorer. */
        if (!MayBeForAll(hwndDlg))
            return FALSE;
    }

    dwResult = AdminJob_Do(nChange == FORALL_PMSHELL ? ADMINJOB_FORALL : ADMINJOB_NOTFORALL, szFolder);

    /* The user has just said no to Windows. */
    if (dwResult == RIGHTS_REFUSED)
        return FALSE;
    if (dwResult != 0)
    {
        Msg_Show(hwndDlg, LOWORD(dwResult), NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    if (nChange == FORALL_PMSHELL && lstrcmpiW(szFolder, szOwn) != 0)
    {
        Logon_MoveTo(szFolder);
        s_fRestart = TRUE;
    }
    s_fWasForAll = nChange == FORALL_PMSHELL;
    if (Logon_SetChoice(choice))
        return TRUE;

    Msg_Show(hwndDlg, IDS_LOGONFAIL, NULL, NULL, MB_OK | MB_ICONERROR);
    return FALSE;
}

/* Windows asks now, once, and not at each sign-in. PMShell starts again with the rights then. */
static BOOL SetAlwaysAdmin(HWND hwndDlg)
{
    DWORD dwResult = AdminJob_Do(ADMINJOB_ALWAYS, L"");

    if (dwResult == 0)
        s_fRestart = TRUE;
    else if (dwResult != RIGHTS_REFUSED)
        Msg_Show(hwndDlg, LOWORD(dwResult), NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
    if (dwResult != 0)
        CheckDlgButton(hwndDlg, IDC_ADMIN, BST_UNCHECKED);
    return dwResult == 0;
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
    Tabs_GoTo(IDC_WINKEY);
    return FALSE;
}

static UINT ReadMostDesks(HWND hwndDlg)
{
    return max(1, min(GetDlgItemInt(hwndDlg, IDC_DESKSMOST, NULL, FALSE), DESKS_MAX));
}

/* With only one there is nothing to press them for. */
static void ShowDeskKeys(HWND hwndDlg)
{
    EnableWindow(GetDlgItem(hwndDlg, IDC_DESKKEYSLABEL), ReadMostDesks(hwndDlg) > 1);
    EnableWindow(GetDlgItem(hwndDlg, IDC_DESKKEYS), ReadMostDesks(hwndDlg) > 1);
}

/* More are open than are to be allowed: says where their windows go. */
static BOOL MayLimitDesks(HWND hwndDlg)
{
    WCHAR szCount[16], szMost[16];

    if (Desks_Count() <= ReadMostDesks(hwndDlg))
        return TRUE;

    wnsprintfW(szCount, ARRAYSIZE(szCount), L"%u", Desks_Count());
    wnsprintfW(szMost, ARRAYSIZE(szMost), L"%u", ReadMostDesks(hwndDlg));
    if (Msg_Show(hwndDlg, IDS_DESKSLIMIT, szCount, szMost, MB_OKCANCEL | MB_ICONEXCLAMATION) == IDOK)
        return TRUE;

    Tabs_GoTo(IDC_DESKSMOST);
    return FALSE;
}

/* FALSE if something could not be done; the user has been told and may try again. */
static BOOL Apply(HWND hwndDlg)
{
    LOGONCHOICE choice = ReadLogonChoice(hwndDlg);
    LOGONCHOICE choiceWas = Logon_GetChoice();
    BOOL fHadApps = g_settings.fApps;
    BOOL fHadExplorer = g_settings.fFoldersInExplorer;
    BOOL fWasAdmin = g_settings.fAdmin;
    int nHadAltTab = g_settings.nAltTab;
    int nHadFindIn = g_settings.nFindIn;
    BOOL fReload = FALSE;
    WCHAR szStart[MAX_PATH];
    WCHAR szPicture[MAX_PATH];
    int nForAll;
    UINT i;

    if (!MayTakeWinKey(hwndDlg) || !ReadStartFolder(hwndDlg, szStart) || !ReadPicture(hwndDlg, szPicture) ||
        !MayLimitDesks(hwndDlg))
        return FALSE;

    nForAll = GetChangeForAll(hwndDlg, choice);
    if (nForAll != FORALL_ASITIS || choice != Logon_GetChoice())
    {
        if (!(nForAll != FORALL_ASITIS ? SetForAll(hwndDlg, nForAll, choice) : SetLogonChoice(hwndDlg, choice)))
            return FALSE;
        Crash_SetChosen(Logon_GetChoice() == LOGON_SHELL);

        /* It may be the one that needs less. */
        choice = Logon_GetChoice();

        /* The Startup group has gained or lost an item. */
        fReload = TRUE;
    }

    if (g_sysint.GetRights() == RIGHTS_ONREQUEST && IsDlgButtonChecked(hwndDlg, IDC_ADMIN) == BST_CHECKED &&
        !SetAlwaysAdmin(hwndDlg))
    {
        /* Who cancels now has changed nothing. */
        if (nForAll == FORALL_ASITIS && choice != choiceWas && Logon_SetChoice(choiceWas))
            Crash_SetChosen(choiceWas == LOGON_SHELL);
        return FALSE;
    }

    for (i = 0; i < ARRAYSIZE(c_aChecks); i++)
        *c_aChecks[i].pfSetting = IsDlgButtonChecked(hwndDlg, c_aChecks[i].idControl) == BST_CHECKED;

    for (i = 0; i < ARRAYSIZE(c_aNumbers); i++)
        *c_aNumbers[i].pnSetting = (int)GetDlgItemInt(hwndDlg, c_aNumbers[i].idControl, NULL, FALSE);

    g_settings.nDesksMost = (int)ReadMostDesks(hwndDlg);

    for (i = 0; i < ARRAYSIZE(c_aLists); i++)
        if (GetChoice(hwndDlg, c_aLists[i].idControl) >= 0)
            *c_aLists[i].pnSetting = GetChoice(hwndDlg, c_aLists[i].idControl);
    Str_Copy(g_settings.szStartFolder, ARRAYSIZE(g_settings.szStartFolder), szStart);
    Str_Copy(g_settings.szBackPicture, ARRAYSIZE(g_settings.szBackPicture), szPicture);
    g_settings.crBackdrop = s_crBackdrop;

    /* First, so that the new group does not come into a workspace that is left here. */
    Workspaces_OnSetting();
    if (g_settings.fApps && !fHadApps)
        Workspaces_PutIn(APPS_REL);
    if (fReload || g_settings.fApps != fHadApps)
        Workspace_Reload(NULL, FALSE);
    s_fNewApps = g_settings.fApps && !fHadApps;
    Workspace_KeepOne();
    Frame_UpdateLooks();

    /* A new choice for the sign-in has given the folders back. */
    if ((fReload || g_settings.fFoldersInExplorer != fHadExplorer) && g_sysint.IsShell() && choice == LOGON_SHELL)
        Logon_TakeFolders();

    HotKeys_UpdateWinKey();
    if (g_settings.nFindIn != nHadFindIn)
        Search_OnLooksIn();
    if (g_settings.nAltTab != nHadAltTab)
        HotKeys_UpdateSwitcher();
    Desks_LimitTo((UINT)g_settings.nDesksMost);
    Desks_TakeKeys(g_sysint.IsShell());
    if (!Settings_SaveOptions())
        Settings_TellNotSaved(hwndDlg);

    /* To give the rights up it takes the next sign-in. */
    if (g_settings.fAdmin != fWasAdmin)
        g_sysint.UpdateAdminStart();
    return TRUE;
}

static INT_PTR CALLBACK SettingsDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        s_fMayForAll = FALSE;
        Fill(hwndDlg);
        return TRUE;

    case WM_DESTROY:
        Tabs_End();
        break;

    case WM_NOTIFY:
        return Tabs_OnNotify((const NMHDR *)lParam);

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_DESKSMOST:
            if (HIWORD(wParam) == EN_CHANGE)
                ShowDeskKeys(hwndDlg);
            break;

        case IDC_FOLDERS:
        case IDC_EXPLORERSTART:
        case IDC_FILEMANSTART:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ShowStart(hwndDlg);
            break;

        case IDC_BACKDROP:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ShowBackdrop(hwndDlg);
            break;

        case IDC_BACKCOLOR:
            AskBackColor(hwndDlg);
            return TRUE;

        case IDC_BACKBROWSE:
            BrowseForPicture(hwndDlg);
            return TRUE;

        case IDC_LOGON_EXPLORER:
        case IDC_LOGON_PMSHELL:
        case IDC_LOGON_SHELL:
            ShowForAll(hwndDlg);
            break;

        case IDC_FORALL:
            if (ReadLogonChoice(hwndDlg) == LOGON_SHELL)
                AskFirst(hwndDlg, IDC_FORALL, MayBeForAll);
            break;

        case IDC_ADMIN:
            AskFirst(hwndDlg, IDC_ADMIN, MayBeAdmin);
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
                EndDialog(hwndDlg, s_fRestart ? RESULT_RESTART : TRUE);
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
    s_fRestart = FALSE;
    nResult = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_SETTINGS), hwndOwner, SettingsDlgProc, 0);
    fApplied = nResult == TRUE;
    if (nResult == RESULT_RESTART)
        g_sysint.Restart();
    if (fApplied && s_fNewApps)
        ShowNewApps();
    return fApplied;
}
