/*
 * TEST_WORKSPACES.C
 *   Workspaces with a name, and which groups are open after a start.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "group.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"

static void Command(UINT id)
{
    SendMessageW(g_hwndFrame, WM_COMMAND, id, 0);
    Pump();
}

static void NameWork(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"Work");
    Dialog_Press(hwndDlg, IDOK);
}

/* All are checked at first; Games goes. */
static void WithoutGames(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WSGROUPS);
    int i;

    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_WSGROUPS), 5);
    for (i = 0; i < Dialog_EntryCount(hwndDlg, IDC_WSGROUPS); i++)
    {
        CHECK(ListView_GetCheckState(hwndList, i));
        if (lstrcmpW(Dialog_GetEntry(hwndDlg, IDC_WSGROUPS, i), L"Games") == 0)
            ListView_SetCheckState(hwndList, i, FALSE);
    }
    Dialog_Press(hwndDlg, IDOK);
}

static void NameThenChoose(HWND hwndDlg)
{
    NameWork(hwndDlg);
    OnNextDialog(WithoutGames);
}

static void MakeWork(void)
{
    g_settings.fWorkspaces = TRUE;
    Workspaces_OnSetting();
    OnNextDialog(NameThenChoose);
    Command(IDM_WORKSPACE_NEW);
    CHECK(DialogCameUp());
}

static const WCHAR *Title(void)
{
    static WCHAR s_szTitle[128];

    GetWindowTextW(g_hwndFrame, s_szTitle, ARRAYSIZE(s_szTitle));
    return s_szTitle;
}

static void a_workspace_shows_only_its_own_groups(void)
{
    Fixture_Reset();
    MakeWork();
    CHECK_INT(Workspaces_Current(), 2);
    CHECK_STR(Title(), L"PMShell - Work");
    CHECK_STR(FindBoxStatus(), L"Now active: Work workspace");
    CHECK(Group(L"Games") == NULL);
    CHECK(Group(L"Tools, Deep") != NULL);

    /* Delete on a minimized group takes it out, and asks nothing. */
    Workspace_OpenGroup(Group(L"Empty"), 0);
    StayOnIcon();
    Key(VK_DELETE, 0);
    CHECK(Group(L"Empty") == NULL);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_STR(FindBoxStatus(), L"Empty is out of the active workspace. The group itself is not deleted.");

    /* Find knows the others too. */
    Key('F', WITH_CTRL);
    Type(L"solit");
    Key(VK_RETURN, 0);
    CHECK(StrStrW(g_outside.szLaunched, L"Solitaire") != NULL);
    Key(VK_ESCAPE, 0);

    Key('1', WITH_CTRL);
    CHECK_STR(Title(), L"PMShell");
    CHECK_STR(FindBoxStatus(), L"Now active: Home workspace");
    CHECK(Group(L"Games") != NULL);
    CHECK(Group(L"Empty") != NULL);

    Key('2', WITH_CTRL);
    CHECK(Group(L"Games") == NULL);
    CHECK(Group(L"Empty") == NULL);
    Key('3', WITH_CTRL);
    CHECK_STR(FindBoxStatus(), L"There is no workspace 3.");

    Command(IDM_WORKSPACE_DELETE);
    CHECK_INT(Workspaces_Current(), WORKSPACE_DEFAULT);
    CHECK(Group(L"Games") != NULL);
}

static BOOL HasMenu(void)
{
    return GetMenuState(GetMenu(g_hwndFrame), IDM_WORKSPACE_NEW, MF_BYCOMMAND) != (UINT)-1;
}

static void turned_off_they_are_not_seen_and_not_lost(void)
{
    Fixture_Reset();
    CHECK(!HasMenu());
    Key('2', WITH_CTRL);
    CHECK_STR(FindBoxStatus(), L"Workspaces are off. Settings on F3, on the tab Groups, turns them on.");
    CHECK_STR(AccessibleDescription(g_hwndMDI), L"");

    MakeWork();
    CHECK(HasMenu());
    g_settings.fWorkspaces = FALSE;
    Workspaces_OnSetting();
    CHECK(!HasMenu());
    CHECK_STR(Title(), L"PMShell");
    CHECK(Group(L"Games") != NULL);
    Key('2', WITH_CTRL);
    CHECK(Group(L"Games") != NULL);

    /* Delete is for the group itself again, and the question says how far that goes. */
    g_outside.nAnswer = IDCANCEL;
    Workspace_OpenGroup(Group(L"Empty"), 0);
    StayOnIcon();
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"for all of your workspaces") != NULL);

    g_settings.fWorkspaces = TRUE;
    Workspaces_OnSetting();
    CHECK_STR(Title(), L"PMShell - Work");
    CHECK(Group(L"Games") == NULL);
}

static void each_workspace_has_its_own_open_groups(void)
{
    Fixture_Reset();
    MakeWork();
    Workspace_OpenGroup(Group(L"Accessories"), 1);
    CHECK_STR(ActiveGroup(), L"Accessories");

    Key('1', WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
    CHECK(IsIconic(Group(L"Accessories")->hwnd));

    Key('2', WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"list of Accessories");
}

static void the_place_of_the_icons_has_the_name_of_the_workspace(void)
{
    Fixture_Reset();
    MakeWork();
    StayOnIcon();
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleDescription(g_hwndMDI), L"Work workspace, visible groups");
}

/* What the next PMShell would do. */
/* A path is longer than the numbers the other sections have; it was cut when the group got another name. */
static void a_long_picture_path_stays_when_the_group_is_renamed(void)
{
    static const WCHAR c_szIcon[] = L"C:\\Program Files\\A program with a long name\\And a folder in it\\pictures.dll,-1234";
    WCHAR szIcon[MAX_PATH + 16];

    Settings_SetGroupIcon(L"Games", c_szIcon);
    Settings_RenameGroup(L"Games", L"Play");
    Settings_GetGroupIcon(L"Play", szIcon, ARRAYSIZE(szIcon));
    CHECK_STR(szIcon, c_szIcon);
    Settings_GetGroupIcon(L"Games", szIcon, ARRAYSIZE(szIcon));
    CHECK_STR(szIcon, L"");
}

static void StartAgain(void)
{
    Workspace_Leave();
    Model_Free(&g_model);
    Workspace_Load();
    Pump();
}

static void the_groups_of_last_time_are_open_again(void)
{
    int nBefore = g_settings.nStartGroups;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    g_settings.nStartGroups = STARTGROUPS_LAST;
    StartAgain();
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK(!IsIconic(Group(L"Games")->hwnd));
    CHECK(!IsIconic(Group(L"Main")->hwnd));
    CHECK(IsIconic(Group(L"Shared")->hwnd));

    /* Save Settings Now holds, whatever is opened later and wherever the user goes in between. */
    g_settings.nStartGroups = STARTGROUPS_SAVED;
    Command(IDM_OPTIONS_SAVENOW);
    ShowWindow(Group(L"Games")->hwnd, SW_MINIMIZE);
    Workspace_OpenGroup(Group(L"Shared"), 0);
    Workspace_Leave();
    Workspace_Enter();
    StartAgain();
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK(!IsIconic(Group(L"Games")->hwnd));
    CHECK(IsIconic(Group(L"Shared")->hwnd));

    g_settings.nStartGroups = STARTGROUPS_MAIN;
    StartAgain();
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK(IsIconic(Group(L"Games")->hwnd));
    g_settings.nStartGroups = nBefore;
}

/* ---- Their order ---- */

static WCHAR s_szMenu[512];

/* The names on the Workspace menu with what is before them: "&1 Home|&2 Work". */
static const WCHAR *NamesOnMenu(void)
{
    HMENU hMenu = CreatePopupMenu();
    WCHAR szEntry[128];
    int i;

    Workspaces_FillMenu(hMenu);
    s_szMenu[0] = L'\0';
    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        GetMenuStringW(hMenu, (UINT)i, szEntry, ARRAYSIZE(szEntry), MF_BYPOSITION);
        if (i > 0)
            lstrcatW(s_szMenu, L"|");
        lstrcatW(s_szMenu, szEntry);
    }
    DestroyMenu(hMenu);
    return s_szMenu;
}

static void CtrlKeyInList(HWND hwndDlg, WPARAM wKey)
{
    BYTE abKeys[256], abBefore[256];

    GetKeyboardState(abBefore);
    CopyMemory(abKeys, abBefore, sizeof(abKeys));
    abKeys[VK_CONTROL] = 0x80;
    SetKeyboardState(abKeys);
    SendDlgItemMessageW(hwndDlg, IDC_WSORDER, WM_KEYDOWN, wKey, 0);
    SetKeyboardState(abBefore);
    Pump();
}

static void PutLastFirst(HWND hwndDlg)
{
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_WSORDER));
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WSORDER), L"2  Work");
    SendDlgItemMessageW(hwndDlg, IDC_WSORDER, LB_SETCURSEL, 2, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WSORDER), L"4  Late");
    CtrlKeyInList(hwndDlg, VK_UP);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WSORDER), L"3  Late");
    Dialog_Press(hwndDlg, IDC_MOVEUP);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WSORDER), L"2  Late");
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_WSORDER));
    Dialog_Press(hwndDlg, IDC_MOVEUP);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WSORDER), L"2  Late");
    Dialog_Press(hwndDlg, IDOK);
}

static void workspaces_can_stand_in_another_order(void)
{
    Fixture_Reset();
    MakeWork();
    Settings_SetWorkspaceName(4, L"Music");
    Settings_SetWorkspaceName(10, L"Late");
    Settings_SetWorkspaceOrder(NULL);
    CHECK_STR(NamesOnMenu(), L"&1 Home\tCtrl+1|&2 Work\tCtrl+2|&4 Music\tCtrl+4|1&0 Late\tCtrl+0");
    Command(IDM_WORKSPACE_FIRST + 9);
    CHECK_STR(Title(), L"PMShell - Late");

    /* Those that are there come one after the other, and who is in one stays in it. */
    OnNextDialog(PutLastFirst);
    Command(IDM_WORKSPACE_ORDER);
    CHECK(DialogCameUp());
    CHECK_STR(Title(), L"PMShell - Late");
    CHECK_STR(NamesOnMenu(), L"&1 Home\tCtrl+1|&2 Late\tCtrl+2|&3 Work\tCtrl+3|&4 Music\tCtrl+4");
    Command(IDM_WORKSPACE_FIRST + 2);
    CHECK_STR(Title(), L"PMShell - Work");
    CHECK(Group(L"Games") == NULL || !Workspaces_Shows(Group(L"Games")));

    /* What makes no sense is not believed. */
    Settings_SetWorkspaceOrder(L"2 1 3 4 5 6 7 8 9 10");
    CHECK_STR(NamesOnMenu(), L"&1 Home\tCtrl+1|&2 Work\tCtrl+2|&4 Music\tCtrl+4|1&0 Late\tCtrl+0");
    Settings_SetWorkspaceOrder(L"1 2 2 4 99999999999 -3");
    CHECK_STR(NamesOnMenu(), L"&1 Home\tCtrl+1|&2 Work\tCtrl+2|&4 Music\tCtrl+4|1&0 Late\tCtrl+0");
    Settings_SetWorkspaceOrder(NULL);
}

void Tests_Workspaces(void)
{
    Test_Suite("Workspaces");

    RUN(a_workspace_shows_only_its_own_groups);
    RUN(turned_off_they_are_not_seen_and_not_lost);
    RUN(each_workspace_has_its_own_open_groups);
    RUN(the_place_of_the_icons_has_the_name_of_the_workspace);
    RUN(the_groups_of_last_time_are_open_again);
    RUN(a_long_picture_path_stays_when_the_group_is_renamed);
    RUN(workspaces_can_stand_in_another_order);
}
