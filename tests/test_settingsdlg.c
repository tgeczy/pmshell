/*
 * TEST_SETTINGSDLG.C
 *   The Settings dialog, F3, and what starts at sign-in. The Startup
 *   folder here is the one in the tests' own Start Menu.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "logon.h"
#include "place.h"
#include "settings.h"

static const WCHAR c_szShortcut[] = L"user\\Startup\\PMShell.lnk";

static BOOL s_fMinOnRun, s_fExplorer, s_fPMShell;

enum { TAB_GENERAL, TAB_GROUPS, TAB_FILES, TAB_SHELL, TAB_STARTUP, TABS };

/* As an arrow key on the row of tabs does. */
static void ChooseTab(HWND hwndDlg, int iTab)
{
    NMHDR nm;

    nm.hwndFrom = GetDlgItem(hwndDlg, IDC_SETTINGSTABS);
    nm.idFrom = IDC_SETTINGSTABS;
    nm.code = TCN_SELCHANGE;
    TabCtrl_SetCurSel(nm.hwndFrom, iTab);
    SendMessageW(hwndDlg, WM_NOTIFY, nm.idFrom, (LPARAM)&nm);
}
static int  s_idFocus;

static void Look(HWND hwndDlg)
{
    s_fMinOnRun = IsDlgButtonChecked(hwndDlg, IDC_MINONRUN) == BST_CHECKED;
    s_fExplorer = IsDlgButtonChecked(hwndDlg, IDC_LOGON_EXPLORER) == BST_CHECKED;
    s_fPMShell = IsDlgButtonChecked(hwndDlg, IDC_LOGON_PMSHELL) == BST_CHECKED;
    s_idFocus = GetDlgCtrlID(GetFocus());
}

static void LookAndPressOK(HWND hwndDlg)
{
    Look(hwndDlg);
    Dialog_Press(hwndDlg, IDOK);
}

static void PressF3(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
}

static void ChooseAndPress(HWND hwndDlg, int idRadio, int idButton)
{
    CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_PMSHELL, idRadio);
    Dialog_Press(hwndDlg, idButton);
}

static void ChoosePMShell(HWND hwndDlg)          { ChooseAndPress(hwndDlg, IDC_LOGON_PMSHELL, IDOK); }
static void ChooseExplorer(HWND hwndDlg)         { ChooseAndPress(hwndDlg, IDC_LOGON_EXPLORER, IDOK); }
static void ChoosePMShellAndCancel(HWND hwndDlg) { ChooseAndPress(hwndDlg, IDC_LOGON_PMSHELL, IDCANCEL); }

static void TickMinimize(HWND hwndDlg)
{
    CheckDlgButton(hwndDlg, IDC_MINONRUN, BST_CHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void UntickMinimize(HWND hwndDlg)
{
    CheckDlgButton(hwndDlg, IDC_MINONRUN, BST_UNCHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

/* The program a shortcut file starts. */
static const WCHAR *ShortcutTarget(const WCHAR *pszLinkFile)
{
    static WCHAR s_szTarget[MAX_PATH];
    IShellLinkW *pLink;
    IPersistFile *pFile;

    s_szTarget[0] = L'\0';
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&pLink)))
        return s_szTarget;

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        if (SUCCEEDED(IPersistFile_Load(pFile, pszLinkFile, STGM_READ)))
            IShellLinkW_GetPath(pLink, s_szTarget, ARRAYSIZE(s_szTarget), NULL, SLGP_RAWPATH);
        IPersistFile_Release(pFile);
    }
    IShellLinkW_Release(pLink);
    return s_szTarget;
}

static void f3_shows_the_settings_as_they_are(void)
{
    Fixture_Reset();
    PressF3(LookAndPressOK);

    CHECK(!s_fMinOnRun);
    CHECK(s_fExplorer && !s_fPMShell);
    CHECK_INT(s_idFocus, IDC_SETTINGSTABS);

    /* OK with nothing changed changes nothing. */
    CHECK(!Fixture_Exists(c_szShortcut));
    CHECK_STR(Focus(), L"list of Main");
}

static void pmshell_after_logon_is_an_item_of_the_startup_group(void)
{
    WCHAR szProgram[MAX_PATH];

    Fixture_Reset();
    PressF3(ChoosePMShell);

    GetModuleFileNameW(NULL, szProgram, ARRAYSIZE(szProgram));
    CHECK(Fixture_Exists(c_szShortcut));
    CHECK_STR(ShortcutTarget(Fixture_Path(c_szShortcut)), szProgram);
    CHECK(Group(L"Startup") != NULL);
    CHECK_STR(Focus(), L"list of Main");

    PressF3(LookAndPressOK);
    CHECK(s_fPMShell && !s_fExplorer);
    CHECK(Fixture_Exists(c_szShortcut));
}

static void back_to_explorer_takes_the_item_away_and_no_other(void)
{
    Fixture_Reset();
    PressF3(ChoosePMShell);
    CHECK(Fixture_MakeFile(L"user\\Startup\\Other.lnk"));

    PressF3(ChooseExplorer);
    CHECK(!Fixture_Exists(c_szShortcut));
    CHECK(Fixture_Exists(L"user\\Startup\\Other.lnk"));
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK_INT(g_outside.cMessages, 0);
}

static void cancel_in_the_settings_changes_nothing(void)
{
    Fixture_Reset();
    PressF3(ChoosePMShellAndCancel);
    CHECK(!Fixture_Exists(c_szShortcut));
}

static void a_setting_and_its_menu_item_agree(void)
{
    Fixture_Reset();

    PressF3(TickMinimize);
    CHECK(g_settings.fMinOnRun);
    CHECK(GetMenuState(GetMenu(g_hwndFrame), IDM_OPTIONS_MINONRUN, MF_BYCOMMAND) & MF_CHECKED);

    PressF3(UntickMinimize);
    CHECK(!g_settings.fMinOnRun);
    CHECK(!(GetMenuState(GetMenu(g_hwndFrame), IDM_OPTIONS_MINONRUN, MF_BYCOMMAND) & MF_CHECKED));
}

/* A file that may not be written to: said, and not only lost at the next start. */
static void settings_that_cannot_be_saved_are_not_lost_in_silence(void)
{
    Fixture_Reset();
    Settings_SaveOptions();
    SetFileAttributesW(Fixture_Path(L"pmshell.ini"), FILE_ATTRIBUTE_READONLY);

    PressF3(TickMinimize);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrIW(g_outside.szMessage, L"pmshell.ini") != NULL);
    CHECK(g_settings.fMinOnRun);

    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_OPTIONS_MINONRUN, 0);
    CHECK_INT(g_outside.cMessages, 2);

    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_OPTIONS_SAVENOW, 0);
    CHECK_INT(g_outside.cMessages, 3);

    SetFileAttributesW(Fixture_Path(L"pmshell.ini"), FILE_ATTRIBUTE_NORMAL);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_OPTIONS_SAVENOW, 0);
    CHECK_INT(g_outside.cMessages, 3);
}

static void SetMinutes(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NOTEMINUTES, L"15");
    Dialog_Press(hwndDlg, IDOK);
}

static void EmptyMinutes(HWND hwndDlg)
{
    CHECK_INT(GetDlgItemInt(hwndDlg, IDC_NOTEMINUTES, NULL, FALSE), 15);
    Dialog_SetText(hwndDlg, IDC_NOTEMINUTES, L"");
    Dialog_Press(hwndDlg, IDOK);
}

static void the_minutes_for_notifications_are_typed_and_kept(void)
{
    Fixture_Reset();
    PressF3(SetMinutes);
    CHECK_INT(g_settings.nNoteMinutes, 15);
    g_settings.nNoteMinutes = 0;
    Settings_Load();
    CHECK_INT(g_settings.nNoteMinutes, 15);

    /* An empty box is the same as 0. */
    PressF3(EmptyMinutes);
    CHECK_INT(g_settings.nNoteMinutes, 0);
}

static WCHAR s_aszFolders[2][32];
static int   s_iFolders;
static BOOL  s_fStartShownBefore;
static BOOL  s_fStartShownAfter;
static WCHAR s_szStart[64];

static BOOL IsStartShown(HWND hwndDlg)
{
    return IsWindowVisible(GetDlgItem(hwndDlg, IDC_EXPLORERSTART)) &&
        IsWindowVisible(GetDlgItem(hwndDlg, IDC_EXPLORERSTARTLABEL));
}

static void ChooseExplorerForFolders(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_FOLDERS);

    ChooseTab(hwndDlg, TAB_FILES);
    s_iFolders = (int)SendMessageW(hwndList, CB_GETCURSEL, 0, 0);
    SendMessageW(hwndList, CB_GETLBTEXT, 0, (LPARAM)s_aszFolders[0]);
    SendMessageW(hwndList, CB_GETLBTEXT, 1, (LPARAM)s_aszFolders[1]);
    SetFocus(hwndList);
    s_fStartShownBefore = IsStartShown(hwndDlg);
    SendMessageW(hwndList, WM_KEYDOWN, VK_DOWN, 0);
    s_fStartShownAfter = IsStartShown(hwndDlg);
    SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_GETLBTEXT, 1, (LPARAM)s_szStart);
    SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_SETCURSEL, EXPLORER_USERFOLDER, 0);
    Dialog_Press(hwndDlg, IDOK);
}

static void LookAtFolders(HWND hwndDlg)
{
    s_iFolders = (int)SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_GETCURSEL, 0, 0);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void what_opens_folders_is_chosen_and_kept(void)
{
    Fixture_Reset();
    PressF3(ChooseExplorerForFolders);
    CHECK_INT(s_iFolders, 0);
    CHECK_STR(s_aszFolders[0], L"File Manager");
    CHECK_STR(s_aszFolders[1], L"Explorer");
    CHECK(g_settings.fFoldersInExplorer);

    /* Where Explorer starts is asked for only when it opens the folders. */
    CHECK(!s_fStartShownBefore && s_fStartShownAfter);
    CHECK_STR(s_szStart, L"My own folder");
    CHECK_INT(g_settings.nExplorerStart, EXPLORER_USERFOLDER);

    g_settings.fFoldersInExplorer = FALSE;
    g_settings.nExplorerStart = EXPLORER_THISPC;
    Settings_Load();
    CHECK(g_settings.fFoldersInExplorer);
    CHECK_INT(g_settings.nExplorerStart, EXPLORER_USERFOLDER);
    PressF3(LookAtFolders);
    CHECK_INT(s_iFolders, 1);
}

static BOOL  s_fFolderShown[2];
static WCHAR s_szTyped[MAX_PATH];
static BOOL  s_fBackInFolder;

static void ChooseStartFolder(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_FILEMANSTART);
    HWND hwndFolder = GetDlgItem(hwndDlg, IDC_STARTFOLDER);

    ChooseTab(hwndDlg, TAB_FILES);
    SetFocus(hwndList);
    s_fFolderShown[0] = IsWindowVisible(hwndFolder);
    SendMessageW(hwndList, WM_KEYDOWN, VK_END, 0);
    s_fFolderShown[1] = IsWindowVisible(hwndFolder);

    /* A name that does not exist is told, and the keyboard is where it can be put right, on whichever tab one was. */
    SetWindowTextW(hwndFolder, L"X:\\not there");
    ChooseTab(hwndDlg, TAB_GROUPS);
    CHECK(!IsWindowVisible(hwndFolder));
    SendMessageW(hwndDlg, WM_COMMAND, IDOK, 0);
    s_fBackInFolder = GetFocus() == hwndFolder && IsWindowVisible(hwndFolder);

    SendMessageW(hwndDlg, WM_COMMAND, IDC_STARTBROWSE, 0);
    GetWindowTextW(hwndFolder, s_szTyped, MAX_PATH);
    Dialog_Press(hwndDlg, IDOK);
}

static void file_manager_can_start_in_a_folder_of_ones_own(void)
{
    WCHAR szFolder[MAX_PATH];

    Fixture_Reset();
    lstrcpynW(szFolder, Fixture_Path(L"user\\Games"), MAX_PATH);
    g_outside.pszBrowsedTo = szFolder;
    PressF3(ChooseStartFolder);
    CHECK(!s_fFolderShown[0] && s_fFolderShown[1]);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(s_fBackInFolder);
    CHECK_STR(g_outside.szBrowsedFrom, L"X:\\not there");
    CHECK_STR(s_szTyped, szFolder);
    CHECK_INT(g_settings.nFileManagerStart, FILEMAN_FOLDER);
    CHECK_STR(g_settings.szStartFolder, szFolder);

    g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.szStartFolder[0] = L'\0';
    Settings_Load();
    CHECK_INT(g_settings.nFileManagerStart, FILEMAN_FOLDER);
    CHECK_STR(g_settings.szStartFolder, szFolder);
    g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.szStartFolder[0] = L'\0';
    Settings_SaveOptions();
}

static BOOL s_fKept;

static void ChooseStartFolderForExplorer(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_EXPLORERSTART);
    HWND hwndFolder = GetDlgItem(hwndDlg, IDC_STARTFOLDER);

    ChooseTab(hwndDlg, TAB_FILES);
    SetFocus(GetDlgItem(hwndDlg, IDC_FOLDERS));
    SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, WM_KEYDOWN, VK_END, 0);
    SetFocus(hwndList);
    s_fFolderShown[0] = IsWindowVisible(hwndFolder);
    SendMessageW(hwndList, WM_KEYDOWN, VK_END, 0);
    s_fFolderShown[1] = IsWindowVisible(hwndFolder);
    SendMessageW(hwndDlg, WM_COMMAND, IDC_STARTBROWSE, 0);
    Dialog_Press(hwndDlg, IDOK);
}

static void LookAtStartFolder(HWND hwndDlg)
{
    ChooseTab(hwndDlg, TAB_FILES);
    GetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, s_szTyped, MAX_PATH);
    s_fKept = IsWindowVisible(GetDlgItem(hwndDlg, IDC_STARTFOLDER)) &&
        SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_GETCURSEL, 0, 0) == EXPLORER_FOLDER;
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* Only File Manager had this. */
static void explorer_can_start_in_a_folder_of_ones_own_too(void)
{
    WCHAR szFolder[MAX_PATH];

    Fixture_Reset();
    g_settings.fFoldersInExplorer = FALSE;
    g_settings.nExplorerStart = EXPLORER_THISPC;
    lstrcpynW(szFolder, Fixture_Path(L"user\\Games"), MAX_PATH);
    g_outside.pszBrowsedTo = szFolder;
    PressF3(ChooseStartFolderForExplorer);
    CHECK(!s_fFolderShown[0] && s_fFolderShown[1]);
    CHECK_INT(g_settings.nExplorerStart, EXPLORER_FOLDER);
    CHECK_STR(g_settings.szStartFolder, szFolder);

    g_settings.nExplorerStart = EXPLORER_THISPC;
    g_settings.szStartFolder[0] = L'\0';
    Settings_Load();
    CHECK_INT(g_settings.nExplorerStart, EXPLORER_FOLDER);
    PressF3(LookAtStartFolder);
    CHECK(s_fKept);
    CHECK_STR(s_szTyped, szFolder);

    g_settings.fFoldersInExplorer = FALSE;
    g_settings.nExplorerStart = EXPLORER_THISPC;
    g_settings.szStartFolder[0] = L'\0';
    Settings_SaveOptions();
}

static WCHAR s_szOther[MAX_PATH];

static void ChooseFolderAndShellAndGiveUp(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_FILEMANSTART, CB_SETCURSEL, FILEMAN_FOLDER, 0);
    SetDlgItemTextW(hwndDlg, IDC_STARTFOLDER, s_szOther);
    CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_SHELL, IDC_LOGON_SHELL);
    SendMessageW(hwndDlg, WM_COMMAND, IDOK, 0);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void JustOK(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDOK);
}

static void a_start_folder_changes_only_with_the_rest(void)
{
    Fixture_Reset();
    lstrcpynW(s_szOther, Fixture_Path(L"user\\Games"), MAX_PATH);
    g_outside.nAnswer = IDCANCEL;
    PressF3(ChooseFolderAndShellAndGiveUp);
    CHECK_STR(g_settings.szStartFolder, L"");
    CHECK_INT(g_settings.nFileManagerStart, FILEMAN_DRIVES);

    /* One on a drive that is not there today does not stand in the way of another setting. */
    Fixture_Reset();
    g_settings.nFileManagerStart = FILEMAN_FOLDER;
    lstrcpyW(g_settings.szStartFolder, L"X:\\away");
    PressF3(JustOK);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_STR(g_settings.szStartFolder, L"X:\\away");
    g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.szStartFolder[0] = L'\0';
    Settings_SaveOptions();
}

/* ---- The rights of an administrator ---- */

static BOOL s_fForAllThere, s_fForAll, s_fAdminThere;

static void Choose(HWND hwndDlg, int idRadio)
{
    CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_SHELL, idRadio);
    SendMessageW(hwndDlg, WM_COMMAND, MAKEWPARAM(idRadio, BN_CLICKED), (LPARAM)GetDlgItem(hwndDlg, idRadio));
}

static void LookAtRights(HWND hwndDlg)
{
    s_fForAllThere = IsWindowEnabled(GetDlgItem(hwndDlg, IDC_FORALL));
    s_fForAll = IsDlgButtonChecked(hwndDlg, IDC_FORALL) == BST_CHECKED;
    s_fAdminThere = IsWindowEnabled(GetDlgItem(hwndDlg, IDC_ADMIN));
}

static void LookAtShellForAll(HWND hwndDlg)
{
    Choose(hwndDlg, IDC_LOGON_SHELL);
    LookAtRights(hwndDlg);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void GiveMyFolder(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_PLACEFOLDER, L"C:\\Everybody\\PMShell");
    Dialog_Press(hwndDlg, IDOK);
}

static void ChooseShellForAll(HWND hwndDlg)
{
    LookAtRights(hwndDlg);
    CHECK(!s_fForAllThere);
    Choose(hwndDlg, IDC_LOGON_SHELL);
    LookAtRights(hwndDlg);
    CHECK(s_fForAllThere && !s_fForAll);
    CheckDlgButton(hwndDlg, IDC_FORALL, BST_CHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void ChooseShellForAllFromMyFolder(HWND hwndDlg)
{
    OnNextDialog(GiveMyFolder);
    ChooseShellForAll(hwndDlg);
}

static void ChooseShellForAllAndGiveUp(HWND hwndDlg)
{
    ChooseShellForAll(hwndDlg);
    CHECK(IsWindow(hwndDlg));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void UntickForAll(HWND hwndDlg)
{
    LookAtRights(hwndDlg);
    CheckDlgButton(hwndDlg, IDC_FORALL, BST_UNCHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void ChooseExplorerForAll(HWND hwndDlg)
{
    Choose(hwndDlg, IDC_LOGON_EXPLORER);
    LookAtRights(hwndDlg);
    Dialog_Press(hwndDlg, IDOK);
}

static void pmshell_is_the_shell_of_everybody_and_explorer_can_be_again(void)
{
    Fixture_Reset();
    CHECK(!Place_IsForAll(L"\\\\server\\share\\PMShell"));
    Place_SetFolder(L"C:\\Windows\\PMShell");

    /* Its folder is one for everybody, and it has the rights: nothing to ask but the one question. */
    PressF3(ChooseShellForAll);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"every account") != NULL);
    CHECK_INT(g_outside.cAsAdmin, 0);
    CHECK_STR(g_outside.szShellForAll, L"C:\\Windows\\PMShell\\pmshell.exe /shell");
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    /* Only for the others not any more. */
    PressF3(UntickForAll);
    CHECK(s_fForAll);
    CHECK_STR(g_outside.szShellForAll, L"");
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    /* And for nobody. */
    PressF3(ChooseExplorer);
    PressF3(ChooseShellForAll);
    PressF3(ChooseExplorerForAll);
    CHECK(s_fForAllThere && s_fForAll);
    CHECK_STR(g_outside.szShellForAll, L"");
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
}

static void a_pmshell_in_ones_own_folder_moves_out_for_everybody(void)
{
    WCHAR szOwn[MAX_PATH], szCommand[MAX_PATH + 16];

    Fixture_Reset();
    SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szOwn);
    PathAppendW(szOwn, L"PMShell");
    Place_SetFolder(szOwn);
    g_outside.nRightsLess = 1;
    PressF3(ChooseShellForAllFromMyFolder);
    CHECK_INT(g_outside.cAsAdmin, 1);
    CHECK_STR(g_outside.szAsAdmin, L"/forall \"C:\\Everybody\\PMShell\"");

    /* From now on that one is the shell, and the one that starts next. */
    CHECK_STR(g_outside.szShell, L"C:\\Everybody\\PMShell\\pmshell.exe /shell");
    CHECK_INT(g_outside.cRestarts, 1);
    CHECK(Logon_GetCommand(FALSE, szCommand, ARRAYSIZE(szCommand)));
    CHECK_STR(szCommand, L"C:\\Everybody\\PMShell\\pmshell.exe");
}

static void who_says_no_to_windows_changes_nothing_for_anybody(void)
{
    Fixture_Reset();
    Place_SetFolder(L"C:\\Windows\\PMShell");
    g_outside.nRightsLess = 1;
    g_outside.fAdminRefused = TRUE;
    PressF3(ChooseShellForAllAndGiveUp);
    CHECK_INT(g_outside.cAsAdmin, 1);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);

    /* An account without the rights is not offered any of it. */
    g_outside.nRightsLess = 2;
    PressF3(LookAtShellForAll);
    CHECK(!s_fForAllThere && !s_fAdminThere);
}

static void TickAdmin(HWND hwndDlg)
{
    LookAtRights(hwndDlg);
    CheckDlgButton(hwndDlg, IDC_ADMIN, BST_CHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void TickAdminAndGiveUp(HWND hwndDlg)
{
    TickAdmin(hwndDlg);
    CHECK(IsWindow(hwndDlg) && IsDlgButtonChecked(hwndDlg, IDC_ADMIN) != BST_CHECKED);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void UntickAdmin(HWND hwndDlg)
{
    CheckDlgButton(hwndDlg, IDC_ADMIN, BST_UNCHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void always_as_administrator_starts_again_only_for_who_has_not_the_rights_yet(void)
{
    Fixture_Reset();
    PressF3(TickAdmin);
    CHECK(s_fAdminThere);
    CHECK(g_settings.fAdmin);
    CHECK_INT(g_outside.cAdminStarts, 1);
    CHECK_INT(g_outside.cRestarts, 0);
    PressF3(UntickAdmin);
    CHECK(!g_settings.fAdmin);
    CHECK_INT(g_outside.cAdminStarts, 2);

    /* Windows asks while the user can hear it, and not at the next sign-in. */
    g_outside.nRightsLess = 1;
    g_outside.fAdminRefused = TRUE;
    PressF3(TickAdminAndGiveUp);
    CHECK_STR(g_outside.szAsAdmin, L"/always");
    CHECK(!g_settings.fAdmin);
    CHECK_INT(g_outside.cRestarts, 0);
    g_outside.fAdminRefused = FALSE;
    PressF3(TickAdmin);
    CHECK(g_settings.fAdmin);
    CHECK_INT(g_outside.cAsAdmin, 2);
    CHECK_INT(g_outside.cRestarts, 1);
}

/* As the user does it, with the space bar. */
static void Tick(HWND hwndDlg, int idBox)
{
    CheckDlgButton(hwndDlg, idBox, BST_CHECKED);
    SendMessageW(hwndDlg, WM_COMMAND, MAKEWPARAM(idBox, BN_CLICKED), (LPARAM)GetDlgItem(hwndDlg, idBox));
}

static void TickBothBoxes(HWND hwndDlg)
{
    Choose(hwndDlg, IDC_LOGON_SHELL);
    g_outside.nAnswer = IDCANCEL;
    Tick(hwndDlg, IDC_ADMIN);
    CHECK(StrStrW(g_outside.szMessage, L"security risk") != NULL);
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_ADMIN) != BST_CHECKED);
    g_outside.nAnswer = IDCANCEL;
    Tick(hwndDlg, IDC_FORALL);
    CHECK(StrStrW(g_outside.szMessage, L"every account") != NULL);
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_FORALL) != BST_CHECKED);

    Tick(hwndDlg, IDC_ADMIN);
    Tick(hwndDlg, IDC_FORALL);
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_ADMIN) == BST_CHECKED);
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_FORALL) == BST_CHECKED);
    CHECK_INT(g_outside.cMessages, 4);
    Dialog_Press(hwndDlg, IDOK);
}

static void each_box_that_reaches_far_says_what_it_does_before_it_is_checked(void)
{
    Fixture_Reset();
    Place_SetFolder(L"C:\\Windows\\PMShell");
    PressF3(TickBothBoxes);

    /* OK does not ask the same once more. */
    CHECK_INT(g_outside.cMessages, 4);
    CHECK(g_settings.fAdmin);
    CHECK_STR(g_outside.szShellForAll, L"C:\\Windows\\PMShell\\pmshell.exe /shell");
}

static WCHAR s_szTwice[64];
static WCHAR s_szNoName[64];
static BOOL  s_afStartReached[2];
static int   s_cSeen;

/* Alt and a letter goes to one thing only on each tab; and all that can be stepped on has a name. */
static void LookAtLettersOfTab(HWND hwndDlg)
{
    BOOL afSeen[256];
    HWND hwnd;

    ZeroMemory(afSeen, sizeof(afSeen));
    for (hwnd = GetWindow(hwndDlg, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        WCHAR szText[128];
        const WCHAR *psz;

        if (!(GetWindowLongW(hwnd, GWL_STYLE) & WS_VISIBLE))
            continue;
        s_cSeen++;

        /* Each tab has its own name, the row has none. */
        if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_TABSTOP) && GetDlgCtrlID(hwnd) != IDC_SETTINGSTABS &&
            AccessibleName(hwnd)[0] == L'\0')
            wsprintfW(s_szNoName, L"%d", GetDlgCtrlID(hwnd));

        GetWindowTextW(hwnd, szText, ARRAYSIZE(szText));
        psz = StrChrW(szText, L'&');
        if (psz == NULL)
            continue;
        if (afSeen[LOBYTE((DWORD_PTR)CharLowerW((WCHAR *)(DWORD_PTR)psz[1]))])
            lstrcpynW(s_szTwice, szText, ARRAYSIZE(s_szTwice));
        afSeen[LOBYTE((DWORD_PTR)CharLowerW((WCHAR *)(DWORD_PTR)psz[1]))] = TRUE;
    }
}

static void LookAtLetters(HWND hwndDlg)
{
    int iTab;
    UINT i;

    s_szTwice[0] = s_szNoName[0] = L'\0';
    s_cSeen = 0;
    for (iTab = 0; iTab < TABS; iTab++)
    {
        ChooseTab(hwndDlg, iTab);
        LookAtLettersOfTab(hwndDlg);
    }

    /* Two lists have the same label; the letter goes to the one that is there. */
    ChooseTab(hwndDlg, TAB_FILES);
    for (i = 0; i < 2; i++)
    {
        HWND hwndStart = GetDlgItem(hwndDlg, i == 0 ? IDC_FILEMANSTART : IDC_EXPLORERSTART);
        MSG msg;

        SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_SETCURSEL, i, 0);
        SendDlgItemMessageW(hwndDlg, IDC_FILEMANSTART, CB_SETCURSEL, FILEMAN_FOLDER, 0);
        SendDlgItemMessageW(hwndDlg, IDC_EXPLORERSTART, CB_SETCURSEL, EXPLORER_FOLDER, 0);
        SendMessageW(hwndDlg, WM_COMMAND, MAKEWPARAM(IDC_FOLDERS, CBN_SELCHANGE), (LPARAM)GetDlgItem(hwndDlg, IDC_FOLDERS));
        LookAtLettersOfTab(hwndDlg);

        SetFocus(GetDlgItem(hwndDlg, IDC_FOLDERS));
        ZeroMemory(&msg, sizeof(msg));
        msg.hwnd = GetFocus();
        msg.message = WM_SYSCHAR;
        msg.wParam = L'r';
        msg.lParam = 1 << 29;
        IsDialogMessageW(hwndDlg, &msg);
        s_afStartReached[i] = GetFocus() == hwndStart &&
            lstrcmpW(AccessibleName(hwndStart), L"Windows+E starts at:") == 0;
    }
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void each_letter_of_the_settings_is_there_once(void)
{
    Fixture_Reset();
    PressF3(LookAtLetters);
    CHECK_STR(s_szTwice, L"");
    CHECK_STR(s_szNoName, L"");
    CHECK(s_afStartReached[0] && s_afStartReached[1]);
    CHECK(s_cSeen > 40);
}

void Tests_SettingsDlg(void)
{
    RUN(the_minutes_for_notifications_are_typed_and_kept);
    RUN(settings_that_cannot_be_saved_are_not_lost_in_silence);
    Test_Suite("Settings, F3");

    RUN(f3_shows_the_settings_as_they_are);
    RUN(pmshell_after_logon_is_an_item_of_the_startup_group);
    RUN(back_to_explorer_takes_the_item_away_and_no_other);
    RUN(cancel_in_the_settings_changes_nothing);
    RUN(a_setting_and_its_menu_item_agree);
    RUN(what_opens_folders_is_chosen_and_kept);
    RUN(file_manager_can_start_in_a_folder_of_ones_own);
    RUN(explorer_can_start_in_a_folder_of_ones_own_too);
    RUN(a_start_folder_changes_only_with_the_rest);
    RUN(pmshell_is_the_shell_of_everybody_and_explorer_can_be_again);
    RUN(a_pmshell_in_ones_own_folder_moves_out_for_everybody);
    RUN(who_says_no_to_windows_changes_nothing_for_anybody);
    RUN(always_as_administrator_starts_again_only_for_who_has_not_the_rights_yet);
    RUN(each_box_that_reaches_far_says_what_it_does_before_it_is_checked);
    RUN(each_letter_of_the_settings_is_there_once);
}
