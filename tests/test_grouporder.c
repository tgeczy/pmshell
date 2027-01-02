/*
 * TEST_GROUPORDER.C
 *   The order of the groups in the list on F6, on the Window menu and in
 *   the workspace, and how many of them the last two show.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "group.h"
#include "groupicon.h"
#include "grouporder.h"
#include "search.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"

/* The entries of the Window menu that are groups, as "1 Main, 2 Games". */
static const WCHAR *MenuGroups(void)
{
    static WCHAR s_szAll[512];
    WCHAR szEntry[128];
    HMENU hMenu = GetSubMenu(GetMenu(g_hwndFrame), MENUPOS_WINDOW);
    int i;

    SendMessageW(g_hwndFrame, WM_INITMENUPOPUP, (WPARAM)hMenu, MAKELPARAM(MENUPOS_WINDOW, FALSE));

    s_szAll[0] = L'\0';
    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        if (GetMenuItemID(hMenu, i) < IDM_WINDOW_CHILDSTART || GetMenuItemID(hMenu, i) > IDM_WINDOW_CHILDEND)
            continue;
        GetMenuStringW(hMenu, (UINT)i, szEntry, ARRAYSIZE(szEntry), MF_BYPOSITION);
        if (s_szAll[0] != L'\0')
            Str_Cat(s_szAll, ARRAYSIZE(s_szAll), L", ");
        Str_Cat(s_szAll, ARRAYSIZE(s_szAll), szEntry);
        if (GetMenuState(hMenu, (UINT)i, MF_BYPOSITION) & MF_CHECKED)
            Str_Cat(s_szAll, ARRAYSIZE(s_szAll), L"*");
    }
    return s_szAll;
}

static WCHAR s_szList[512];

static void ReadList(HWND hwndDlg)
{
    WCHAR szEntry[128];
    int i;

    s_szList[0] = L'\0';
    for (i = 0; i < Dialog_EntryCount(hwndDlg, IDC_GROUPS); i++)
    {
        lstrcpynW(szEntry, Dialog_GetEntry(hwndDlg, IDC_GROUPS, i), ARRAYSIZE(szEntry));
        *StrRChrW(szEntry, NULL, L',') = L'\0';
        if (i > 0)
            Str_Cat(s_szList, ARRAYSIZE(s_szList), L"; ");
        Str_Cat(s_szList, ARRAYSIZE(s_szList), szEntry);
    }
}

static void PickGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    Dialog_Press(hwndDlg, IDOK);
}

static void PressF6(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
}

/* Games twice, Shared once, in the ways a user opens a group. */
static void VisitSome(void)
{
    PressF6(PickGames);
    CHECK_STR(ActiveGroup(), L"Games");
    StayOnIcon();
    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of Games");

    MenuGroups();
    SendMessageW(g_hwndFrame, WM_COMMAND,
        IDM_WINDOW_CHILDSTART + (UINT)Model_IndexOfGroup(&g_model, Group(L"Shared")), 0);
    CHECK_STR(Focus(), L"list of Shared");
}

static void by_name_is_the_order_until_the_user_wants_another(void)
{
    Fixture_Reset();
    VisitSome();
    CHECK_STR(MenuGroups(), L"&1 Main, &2 Accessories, &3 Empty, &4 Games, &5 Shared*, &6 Tools, Deep");
}

static void SortByVisits(HWND hwndDlg)
{
    CHECK(IsWindowVisible(GetDlgItem(hwndDlg, IDC_SORT)));
    SendMessageW(hwndDlg, WM_COMMAND, IDM_SORT_VISITS, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Shared, current");
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_GROUPS));
    ReadList(hwndDlg);
    Dialog_Press(hwndDlg, IDOK);
}

static void SortByName(HWND hwndDlg)
{
    SendMessageW(hwndDlg, WM_COMMAND, IDM_SORT_NAME, 0);
    ReadList(hwndDlg);
    Dialog_Press(hwndDlg, IDOK);
}

static void the_groups_opened_most_come_first_but_main_stays(void)
{
    Fixture_Reset();
    VisitSome();
    PressF6(SortByVisits);
    CHECK_STR(s_szList, L"Main; Games; Shared; Accessories; Empty; Tools, Deep");
    CHECK_STR(MenuGroups(), L"&1 Main, &2 Games, &3 Shared*, &4 Accessories, &5 Empty, &6 Tools, Deep");

    /* It is remembered, and so are the visits. */
    g_settings.nGroupOrder = GROUPS_BYNAME;
    Settings_Load();
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYVISITS);
    Workspace_Reload(NULL, FALSE);
    CHECK_INT(Group(L"Games")->cVisits, 2);

    PressF6(SortByName);
    CHECK_STR(s_szList, L"Main; Accessories; Empty; Games; Shared; Tools, Deep");
}

static void passing_a_group_is_not_a_visit(void)
{
    UINT i;

    Fixture_Reset();
    Key(VK_F4, WITH_CTRL);
    Key(VK_DOWN, 0);
    Key(VK_DOWN, 0);
    Key(VK_F6, WITH_CTRL);
    Key(VK_F5, 0);
    for (i = 0; i < g_model.cGroups; i++)
        CHECK_INT(g_model.ppGroups[i]->cVisits, 0);
}

static void a_group_with_a_new_name_keeps_its_visits(void)
{
    Fixture_Reset();
    VisitSome();
    Settings_RenameGroup(L"Games", L"Play");
    CHECK_INT(Settings_GetVisits(L"Play"), 2);
    CHECK_INT(Settings_GetVisits(L"Games"), 0);
}

static void NameItPlay(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"Play");
    Dialog_Press(hwndDlg, IDOK);
}

static void a_group_inside_a_renamed_one_keeps_its_visits_too(void)
{
    Fixture_Reset();
    Fixture_MakeFile(L"user\\Tools\\Hammer.lnk");
    Key(VK_F5, 0);
    Workspace_VisitGroup(Group(L"Tools, Deep"));
    Workspace_VisitGroup(Group(L"Tools"));
    StayOnIcon();
    OnNextDialog(NameItPlay);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK(Group(L"Play, Deep") != NULL);
    CHECK_INT(Settings_GetVisits(L"Play"), 1);
    CHECK_INT(Settings_GetVisits(L"Play\\Deep"), 1);
    CHECK_INT(Settings_GetVisits(L"Tools\\Deep"), 0);
}

static void a_deleted_group_is_forgotten(void)
{
    Fixture_Reset();
    Workspace_VisitGroup(Group(L"Games"));
    CHECK_INT(Settings_GetVisits(L"Games"), 1);
    StayOnIcon();
    Key(VK_DELETE, 0);
    CHECK(Group(L"Games") == NULL);
    CHECK_INT(Settings_GetVisits(L"Games"), 0);
}

static void the_menu_shows_as_many_groups_as_the_user_wants(void)
{
    Fixture_Reset();
    g_settings.nMenuGroups = 2;
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories");
    g_settings.nMenuGroups = 0;
    CHECK_STR(MenuGroups(), L"");
    g_settings.nMenuGroups = 100;
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories, &3 Empty, &4 Games, &5 Shared, &6 Tools, Deep");
}

static void ChooseInSettings(HWND hwndDlg)
{
    CHECK_INT(SendDlgItemMessageW(hwndDlg, IDC_GROUPORDER, CB_GETCURSEL, 0, 0), GROUPS_BYNAME);
    CHECK_INT(GetDlgItemInt(hwndDlg, IDC_MENUGROUPS, NULL, FALSE), 10);
    SendDlgItemMessageW(hwndDlg, IDC_GROUPORDER, CB_SETCURSEL, GROUPS_BYVISITS, 0);
    Dialog_SetText(hwndDlg, IDC_MENUGROUPS, L"3");
    Dialog_Press(hwndDlg, IDOK);
}

static void both_are_in_the_settings_too(void)
{
    Fixture_Reset();
    VisitSome();
    OnNextDialog(ChooseInSettings);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK_STR(MenuGroups(), L"&1 Main, &2 Games, &3 Shared*");
}

/* TRUE if the icon of the first group comes before the other. */
static BOOL IsBefore(const WCHAR *pszFirst, const WCHAR *pszSecond)
{
    Pump();
    return GroupIcon(pszFirst) >= 0 && GroupIcon(pszFirst) < GroupIcon(pszSecond);
}

/* ---- An order of the user's own ---- */

/* The key with Ctrl, and what the dialog does upon it, which comes as a command a moment later. */
static void PressInList(HWND hwndDlg, UINT vkKey)
{
    MSG msg;

    Dialog_Key(hwndDlg, IDC_GROUPS, vkKey, WITH_CTRL);
    while (PeekMessageW(&msg, hwndDlg, WM_COMMAND, WM_COMMAND, PM_REMOVE))
        DispatchMessageW(&msg);
}

static const WCHAR *Place(HWND hwndDlg)
{
    static WCHAR s_szPlace[128];

    GetDlgItemTextW(hwndDlg, IDC_PLACE, s_szPlace, ARRAYSIZE(s_szPlace));
    return s_szPlace;
}

/* An order of one's own from another test is still in the settings. */
static void ResetWithoutOrder(void)
{
    UINT i;

    WritePrivateProfileStringW(L"Places", NULL, NULL, Fixture_Path(L"pmshell.ini"));
    for (i = 0; i < g_model.cGroups; i++)
        g_model.ppGroups[i]->nPlace = 0;
    Fixture_Reset();
    Settings_SaveOptions();
}

static void MoveAndGoToFind(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    PressInList(hwndDlg, VK_UP);
    CHECK(IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    Search_Show();
}

/* Who goes on to another part of PMShell from the list has not said Cancel. */
static void leaving_the_list_for_find_keeps_the_new_order(void)
{
    WCHAR szPlaces[256];

    ResetWithoutOrder();
    OnNextDialog(MoveAndGoToFind);
    Key(VK_F6, 0);
    Pump();
    CHECK(DialogCameUp());
    CHECK(Search_HasFocus());
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYHAND);
    CHECK(GetPrivateProfileSectionW(L"Places", szPlaces, ARRAYSIZE(szPlaces), Fixture_Path(L"pmshell.ini")) != 0);
    Search_Cancel();
    ResetWithoutOrder();
}

static void MoveSome(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);

    /* Up twice with the key, past Empty and Accessories; the user stays on it. */
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    PressInList(hwndDlg, VK_UP);
    PressInList(hwndDlg, VK_UP);
    ReadList(hwndDlg);
    CHECK_STR(s_szList, L"Main; Games; Accessories; Empty; Shared; Tools, Deep");
    CHECK_INT(Dialog_GetChosen(hwndDlg, IDC_GROUPS), 1);
    CHECK_STR(Place(hwndDlg), L"Place 2 of 6, after Main");

    /* The buttons do the same, and the keyboard goes back to the list. */
    Dialog_Press(hwndDlg, IDC_MOVEDOWN);
    CHECK_INT(Dialog_GetChosen(hwndDlg, IDC_GROUPS), 2);
    CHECK(GetFocus() == hwndList);
    Dialog_Press(hwndDlg, IDC_MOVEUP);

    /* Main can move as well; at the ends one only hears where one is. */
    Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Main, current");
    PressInList(hwndDlg, VK_UP);
    CHECK_INT(Dialog_GetChosen(hwndDlg, IDC_GROUPS), 0);
    CHECK_STR(Place(hwndDlg), L"Place 1 of 6");
    PressInList(hwndDlg, VK_DOWN);
    Dialog_Choose(hwndDlg, IDC_GROUPS, 5);
    PressInList(hwndDlg, VK_DOWN);
    ReadList(hwndDlg);
    CHECK_STR(s_szList, L"Games; Main; Accessories; Empty; Shared; Tools, Deep");

    /* Nothing is written down before the user says so. The dialog stays. */
    CHECK_INT(Settings_GetPlace(L"Games"), 0);
    CHECK(IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    Dialog_Press(hwndDlg, IDC_APPLY);
    CHECK_INT(Settings_GetPlace(L"Games"), 1);
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    CHECK(GetFocus() == hwndList);
    CHECK(IsBefore(L"Games", L"Accessories"));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void ChangeAndThinkBetterOfIt(HWND hwndDlg)
{
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    SendMessageW(hwndDlg, WM_COMMAND, IDM_SORT_VISITS, 0);
    CHECK(IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, open") || Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    PressInList(hwndDlg, VK_UP);
    ReadList(hwndDlg);
    CHECK_STR(s_szList, L"Games; Main; Shared; Accessories; Empty; Tools, Deep");
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void MoveSomeMore(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Shared, current") || Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Shared, open") ||
        Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Shared, minimized"));
    PressInList(hwndDlg, VK_UP);
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* Who chooses Cancel finds the groups as they were. */
static void cancel_leaves_the_groups_as_they_were(void)
{
    ResetWithoutOrder();
    VisitSome();
    PressF6(ChangeAndThinkBetterOfIt);
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYNAME);
    CHECK_STR(MenuGroups(), L"&1 Main, &2 Accessories, &3 Empty, &4 Games, &5 Shared*, &6 Tools, Deep");
    CHECK_INT(Settings_GetPlace(L"Games"), 0);
    CHECK_INT(Group(L"Games")->nPlace, 0);
    Settings_Load();
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYNAME);

    /* An order of one's own that was there before is there again. */
    ResetWithoutOrder();
    PressF6(MoveSome);
    PressF6(SortByName);
    PressF6(MoveSomeMore);
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories, &3 Empty, &4 Games, &5 Shared, &6 Tools, Deep");
    CHECK_INT(Settings_GetPlace(L"Games"), 1);
    CHECK_INT(Group(L"Games")->nPlace, 1);
}

static BOOL s_fApplyThen;

/* The folder has its new name at once; the order waits for the user, and goes on under the new name. */
static void LeaveAfterRename(HWND hwndDlg)
{
    ReadList(hwndDlg);
    CHECK_STR(s_szList, L"Main; Accessories; Play; Empty; Shared; Tools, Deep");
    CHECK(IsWindowEnabled(GetDlgItem(hwndDlg, IDC_APPLY)));
    CHECK_INT(Settings_GetPlace(L"Play"), 0);
    if (s_fApplyThen)
        Dialog_Press(hwndDlg, IDC_APPLY);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void NameItPlayAndGoOn(HWND hwndDlg)
{
    OnNextDialog(LeaveAfterRename);
    NameItPlay(hwndDlg);
}

static void MoveRenameAndLeave(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    PressInList(hwndDlg, VK_UP);

    /* Only when this is over can the next dialog come up. */
    OnNextDialog(NameItPlayAndGoOn);
    PostMessageW(hwndDlg, WM_COMMAND, IDC_RENAME, 0);
}

static void a_group_renamed_meanwhile_keeps_its_new_place_too(void)
{
    ResetWithoutOrder();
    s_fApplyThen = TRUE;
    PressF6(MoveRenameAndLeave);
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories, &3 Play, &4 Empty, &5 Shared, &6 Tools, Deep");
    CHECK_INT(Settings_GetPlace(L"Play"), 3);

    ResetWithoutOrder();
    s_fApplyThen = FALSE;
    PressF6(MoveRenameAndLeave);
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories, &3 Empty, &4 Play, &5 Shared, &6 Tools, Deep");
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYNAME);
}

static void groups_can_be_put_in_an_order_of_ones_own(void)
{
    ResetWithoutOrder();
    PressF6(MoveSome);
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYHAND);
    CHECK_STR(MenuGroups(), L"&1 Games, &2 Main*, &3 Accessories, &4 Empty, &5 Shared, &6 Tools, Deep");
    CHECK(IsBefore(L"Games", L"Accessories"));
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(ActiveGroup(), L"Games");

    /* It is written down, and read again. */
    CHECK_INT(Settings_GetPlace(L"Games"), 1);
    CHECK_INT(Settings_GetPlace(L""), 2);
    Workspace_Reload(NULL, FALSE);
    CHECK_STR(MenuGroups(), L"&1 Games*, &2 Main, &3 Accessories, &4 Empty, &5 Shared, &6 Tools, Deep");
}

static void the_own_order_knows_new_renamed_and_deleted_groups(void)
{
    ResetWithoutOrder();
    PressF6(MoveSome);

    /* What is new comes last, also if its name does not. */
    SHCreateDirectoryExW(NULL, Fixture_Path(L"user\\Banking"), NULL);
    Key(VK_F5, 0);
    CHECK_STR(MenuGroups(), L"&1 Games, &2 Main*, &3 Accessories, &4 Empty, &5 Shared, &6 Tools, Deep, &7 Banking");
    RemoveDirectoryW(Fixture_Path(L"user\\Banking"));

    Settings_RenameGroup(L"Games", L"Play");
    CHECK_INT(Settings_GetPlace(L"Play"), 1);
    CHECK_INT(Settings_GetPlace(L"Games"), 0);
    Settings_ForgetGroup(L"Play");
    CHECK_INT(Settings_GetPlace(L"Play"), 0);
}

static void ChooseOwnOrder(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_GROUPORDER, CB_SETCURSEL, GROUPS_BYHAND, 0);
    Dialog_Press(hwndDlg, IDOK);
}

static void going_back_to_the_own_order_finds_it_as_it_was(void)
{
    ResetWithoutOrder();
    PressF6(MoveSome);
    g_settings.nGroupOrder = GROUPS_BYNAME;
    CHECK_STR(MenuGroups(), L"&1 Main*, &2 Accessories, &3 Empty, &4 Games, &5 Shared, &6 Tools, Deep");
    OnNextDialog(ChooseOwnOrder);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK_STR(MenuGroups(), L"&1 Games, &2 Main*, &3 Accessories, &4 Empty, &5 Shared, &6 Tools, Deep");
}

/* The dialog also asks where an item goes; there is nothing to sort then. */
static void LookForSort(HWND hwndDlg)
{
    CHECK(!IsWindowVisible(GetDlgItem(hwndDlg, IDC_SORT)));
    CHECK(!IsWindowVisible(GetDlgItem(hwndDlg, IDC_APPLY)));
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_MOVEUP)));
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_DOWN, WITH_CTRL);
    CHECK_INT(g_settings.nGroupOrder, GROUPS_BYNAME);
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_SORT)));
    CHECK(!IsWindowVisible(GetDlgItem(hwndDlg, IDC_RENAME)));
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_DELETE)));
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 0);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void moving_an_item_has_no_sort_button(void)
{
    Fixture_Reset();
    OnNextDialog(LookForSort);
    Key(VK_F7, 0);
    CHECK(DialogCameUp());
}

/* ---- The groups shown as icons: as many as on the Window menu, and in the same order ---- */

static BOOL IsShown(const WCHAR *pszName)
{
    Pump();
    return GroupIcon(pszName) >= 0 || IsWindowVisible(Group(pszName)->hwnd);
}

static void ShowThree(int nOrder)
{
    g_settings.nMenuGroups = 3;
    g_settings.nGroupOrder = nOrder;
    Workspace_Reload(NULL, FALSE);
    Pump();
}

static void the_workspace_shows_only_the_first_groups(void)
{
    Fixture_Reset();
    ShowThree(GROUPS_BYNAME);
    CHECK(IsShown(L"Main"));
    CHECK(IsShown(L"Accessories"));
    CHECK(IsShown(L"Empty"));
    CHECK(!IsShown(L"Games"));
    CHECK(!IsShown(L"Tools, Deep"));

    /* And no key goes where nothing is to be seen. */
    Key(VK_F4, WITH_CTRL);
    Key(VK_END, 0);
    CHECK_STR(ActiveGroup(), L"Empty");
    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Empty");
    Type(L"g");
    CHECK_STR(ActiveGroup(), L"Empty");
    CHECK_STR(Focus(), L"workspace");
}

static void the_arrows_and_the_icons_follow_the_order_too(void)
{
    Fixture_Reset();
    VisitSome();
    ShowThree(GROUPS_BYVISITS);
    Workspace_OpenGroup(Group(L"Main"), -1);
    ShowWindow(Group(L"Games")->hwnd, SW_MINIMIZE);
    ShowWindow(Group(L"Shared")->hwnd, SW_MINIMIZE);
    Workspace_OpenGroup(Group(L"Main"), -1);
    Key(VK_F4, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Main");

    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Games");
    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Shared");
    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Shared");
    CHECK(!IsShown(L"Accessories"));
    CHECK(IsBefore(L"Main", L"Games"));
    CHECK(IsBefore(L"Games", L"Shared"));

    /* A smaller window has fewer in a row; the order stays. */
    SetWindowPos(g_hwndFrame, NULL, 0, 0, 380, 500, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    CHECK(IsBefore(L"Main", L"Games"));
    CHECK(IsBefore(L"Games", L"Shared"));
    SetWindowPos(g_hwndFrame, NULL, 0, 0, 800, 600, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    CHECK(IsBefore(L"Main", L"Games"));
    CHECK(IsBefore(L"Games", L"Shared"));
}

/* Windows lays out the icons itself when it cascades or tiles, in an order of its own. */
static void cascade_and_tile_leave_the_icons_in_order(void)
{
    static const UINT c_avkKeys[] = { VK_F5, VK_F4 };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_avkKeys); i++)
    {
        Fixture_Reset();
        Key(VK_F4, WITH_CTRL);
        Key(VK_END, 0);
        Key(VK_UP, 0);
        Key(c_avkKeys[i], WITH_SHIFT);
        CHECK(IsBefore(L"Main", L"Accessories"));
        CHECK(IsBefore(L"Accessories", L"Empty"));
        CHECK(IsBefore(L"Empty", L"Games"));
        CHECK(IsBefore(L"Games", L"Shared"));
        CHECK(IsBefore(L"Shared", L"Tools, Deep"));
        CHECK_STR(ActiveGroup(), L"Shared");
    }
}

/* One that is not among the first is there while the user is on it. */
static void a_group_put_away_is_shown_until_the_user_goes_on(void)
{
    Fixture_Reset();
    ShowThree(GROUPS_BYNAME);
    Workspace_OpenGroup(Group(L"Shared"), -1);
    CHECK(IsShown(L"Shared"));
    StayOnIcon();
    CHECK_STR(ActiveGroup(), L"Shared");
    CHECK(IsShown(L"Shared"));
    CHECK_STR(AccessibleName(g_hwndMDI), L"Shared, minimized group");
    CHECK(IsBefore(L"Empty", L"Shared"));

    Key(VK_UP, 0);
    CHECK_STR(ActiveGroup(), L"Empty");
    CHECK(!IsShown(L"Shared"));

    /* It is still there for F6 and for Ctrl+F6. */
    PressF6(PickGames);
    CHECK_STR(Focus(), L"list of Games");
    CHECK(IsShown(L"Games"));
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Shared");
    CHECK(IsShown(L"Shared"));
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Games");
    CHECK(!IsShown(L"Shared"));
}

static void ShowTwoByVisits(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_GROUPORDER, CB_SETCURSEL, GROUPS_BYVISITS, 0);
    Dialog_SetText(hwndDlg, IDC_MENUGROUPS, L"2");
    Dialog_Press(hwndDlg, IDOK);
}

static void the_icons_follow_the_settings_and_the_sort_button_at_once(void)
{
    Fixture_Reset();
    PressF6(PickGames);
    Key(VK_F4, WITH_CTRL);
    Workspace_OpenGroup(Group(L"Main"), -1);
    CHECK(IsShown(L"Accessories"));

    OnNextDialog(ShowTwoByVisits);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK(IsShown(L"Games"));
    CHECK(!IsShown(L"Accessories"));

    PressF6(SortByName);
    CHECK(!IsShown(L"Games"));
    CHECK(IsShown(L"Accessories"));
}

static void PickTheCurrentOne(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Games, current");
    Dialog_Press(hwndDlg, IDOK);
}

/* It counts as a visit, though no window changes, and so the order may be another one. */
static void picking_the_group_one_is_in_brings_the_icons_up_to_date(void)
{
    Fixture_Reset();
    Workspace_VisitGroup(Group(L"Accessories"));
    Key(VK_F4, WITH_CTRL);
    Workspace_VisitGroup(Group(L"Games"));
    g_settings.nMenuGroups = 2;
    g_settings.nGroupOrder = GROUPS_BYVISITS;
    Workspace_Reload(NULL, FALSE);
    CHECK(IsShown(L"Accessories"));

    PressF6(PickTheCurrentOne);
    CHECK(!IsShown(L"Accessories"));
}

/* The one beside it is the one the arrows would go to. */
static void after_a_deleted_group_comes_the_next_in_the_order(void)
{
    Fixture_Reset();
    VisitSome();
    ShowThree(GROUPS_BYVISITS);
    ShowWindow(Group(L"Shared")->hwnd, SW_MINIMIZE);
    Workspace_OpenGroup(Group(L"Games"), -1);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_DELETEGROUP, 0);
    CHECK_STR(ActiveGroup(), L"Shared");

    Key(VK_DELETE, 0);
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK(IsShown(L"Accessories"));
}

static void PickOpenGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, current"));
    Dialog_Press(hwndDlg, IDOK);
}

static void TakeMicrophone(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_ICONLIST);

    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Chosen by PMShell");
    CHECK(GetFocus() == hwndList);
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_ICONLIST, L"Microphone"));
    Dialog_Press(hwndDlg, IDOK);
}

static void TakeFromFile(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Microphone");
    Dialog_Press(hwndDlg, IDC_BROWSE);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Number 4 in shell32.dll");
    Dialog_Press(hwndDlg, IDOK);
}

static void ChangeIcon(void (*pfnInDialog)(HWND hwndDlg))
{
    HICON hBefore = Workspace_GetActive()->hIcon;

    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_GROUPICON, 0);
    CHECK(DialogCameUp());
    CHECK(Workspace_GetActive()->hIcon != NULL && Workspace_GetActive()->hIcon != hBefore);
}

static void each_group_has_a_picture_and_the_user_can_choose_it(void)
{
    WCHAR szIcon[MAX_PATH];

    Fixture_Reset();
    CHECK_INT(GroupIcon_GetOwn(Group(L"Main")), IDI_WINDOW);
    CHECK_INT(GroupIcon_GetOwn(Group(L"Accessories")), IDI_TOOLBOX);
    CHECK_INT(GroupIcon_GetOwn(Group(L"Games")), IDI_DICE);
    CHECK_INT(GroupIcon_GetOwn(Group(L"Empty")), IDI_GROUP);

    Workspace_OpenGroup(Group(L"Games"), 0);
    ChangeIcon(TakeMicrophone);
    Settings_GetGroupIcon(L"Games", szIcon, ARRAYSIZE(szIcon));
    CHECK_STR(szIcon, L"microphone");

    g_outside.pszIconPicked = L"%SystemRoot%\\system32\\shell32.dll";
    g_outside.iIconPicked = 3;
    ChangeIcon(TakeFromFile);
    Settings_GetGroupIcon(L"Games", szIcon, ARRAYSIZE(szIcon));
    CHECK_STR(szIcon, L"%SystemRoot%\\system32\\shell32.dll,3");

    /* The list on F6 has them too, and its lines say what they said. */
    PressF6(PickOpenGames);
}

/* Four dots by two, and only the two columns in the middle are red. */
static void MakePhoto(const WCHAR *pszName)
{
    static const BYTE c_ab[] = { 'B', 'M', 78, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 4, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0,
        0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        255, 0, 0, 0, 0, 255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 0, 0, 255, 0, 0, 255, 255, 0, 0 };
    HANDLE hFile = CreateFileW(Fixture_Path(pszName), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD cb;

    CHECK(hFile != INVALID_HANDLE_VALUE && WriteFile(hFile, c_ab, sizeof(c_ab), &cb, NULL));
    CloseHandle(hFile);
}

/* All of the icon is the red of the middle, to its edges. */
static void CheckRed(HICON hIcon)
{
    HDC hdcScreen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, 16, 16);
    HGDIOBJ hOld = SelectObject(hdc, hbm);
    int x;

    CHECK(DrawIconEx(hdc, 0, 0, hIcon, 16, 16, 0, NULL, DI_NORMAL));
    for (x = 0; x < 16; x += 5)
    {
        COLORREF cr = GetPixel(hdc, x, x);

        CHECK(GetRValue(cr) > 240 && GetGValue(cr) < 16 && GetBValue(cr) < 16);
    }
    SelectObject(hdc, hOld);
    DeleteObject(hbm);
    DeleteDC(hdc);
    ReleaseDC(NULL, hdcScreen);
}

static BOOL IsKept(const WCHAR *pszName)
{
    WCHAR szFile[MAX_PATH];

    wnsprintfW(szFile, ARRAYSIZE(szFile), L"Pictures\\%s", pszName);
    return PathFileExistsW(Fixture_Path(szFile));
}

static void TakePhotoAndCancel(HWND hwndDlg)
{
    g_outside.pszPicturePicked = Fixture_Path(L"pmshell.ini");
    Dialog_Press(hwndDlg, IDC_BROWSEPHOTO);
    CHECK(StrStrW(g_outside.szMessage, L"cannot read the picture") != NULL);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Chosen by PMShell");

    g_outside.pszPicturePicked = Fixture_Path(L"Family.bmp");
    Dialog_Press(hwndDlg, IDC_BROWSEPHOTO);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Your picture Family");
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_ICONLIST));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void TakePhoto(HWND hwndDlg)
{
    g_outside.pszPicturePicked = Fixture_Path(L"Family.bmp");
    Dialog_Press(hwndDlg, IDC_BROWSEPHOTO);
    Dialog_Press(hwndDlg, IDOK);
}

static void LeaveAsItIs(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_ICONLIST), L"Your picture Family");
    Dialog_Press(hwndDlg, IDOK);
}

static void TakeStar(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_ICONLIST, L"Star"));
    Dialog_Press(hwndDlg, IDOK);
}

static void a_photo_can_be_the_picture_of_a_group(void)
{
    WCHAR szIcon[MAX_PATH];

    Fixture_Reset();
    MakePhoto(L"Family.bmp");
    Workspace_OpenGroup(Group(L"Games"), 0);

    OnNextDialog(TakePhotoAndCancel);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_GROUPICON, 0);
    CHECK(DialogCameUp());
    CHECK(!IsKept(L"Family.ico"));

    /* The photo may go, and the group keeps its picture. */
    ChangeIcon(TakePhoto);
    DeleteFileW(Fixture_Path(L"Family.bmp"));
    Settings_GetGroupIcon(L"Games", szIcon, ARRAYSIZE(szIcon));
    CHECK_STR(szIcon, L"photo:Family.ico");
    ChangeIcon(LeaveAsItIs);
    CHECK(IsKept(L"Family.ico"));
    CheckRed(Workspace_GetActive()->hIcon);

    /* A second one of that name has its own file; and when it has another picture, only that one goes. */
    MakePhoto(L"Family.bmp");
    Workspace_OpenGroup(Group(L"Accessories"), 0);
    ChangeIcon(TakePhoto);
    CHECK(IsKept(L"Family.ico") && IsKept(L"Family (2).ico"));
    ChangeIcon(TakeStar);
    CHECK(IsKept(L"Family.ico") && !IsKept(L"Family (2).ico"));

    /* What the settings have never leads out of the folder. */
    MakePhoto(L"out.ico");
    Settings_SetGroupIcon(L"Accessories", L"photo:..\\out.ico");
    ChangeIcon(TakeStar);
    CHECK(PathFileExistsW(Fixture_Path(L"out.ico")));
}

void Tests_GroupOrder(void)
{
    Test_Suite("The order of the groups");

    RUN(by_name_is_the_order_until_the_user_wants_another);
    RUN(leaving_the_list_for_find_keeps_the_new_order);
    RUN(the_groups_opened_most_come_first_but_main_stays);
    RUN(passing_a_group_is_not_a_visit);
    RUN(a_group_with_a_new_name_keeps_its_visits);
    RUN(a_group_inside_a_renamed_one_keeps_its_visits_too);
    RUN(a_deleted_group_is_forgotten);
    RUN(the_menu_shows_as_many_groups_as_the_user_wants);
    RUN(both_are_in_the_settings_too);
    RUN(groups_can_be_put_in_an_order_of_ones_own);
    RUN(cancel_leaves_the_groups_as_they_were);
    RUN(a_group_renamed_meanwhile_keeps_its_new_place_too);
    RUN(the_own_order_knows_new_renamed_and_deleted_groups);
    RUN(going_back_to_the_own_order_finds_it_as_it_was);
    RUN(moving_an_item_has_no_sort_button);
    RUN(the_workspace_shows_only_the_first_groups);
    RUN(the_arrows_and_the_icons_follow_the_order_too);
    RUN(cascade_and_tile_leave_the_icons_in_order);
    RUN(a_group_put_away_is_shown_until_the_user_goes_on);
    RUN(the_icons_follow_the_settings_and_the_sort_button_at_once);
    RUN(picking_the_group_one_is_in_brings_the_icons_up_to_date);
    RUN(each_group_has_a_picture_and_the_user_can_choose_it);
    RUN(a_photo_can_be_the_picture_of_a_group);
    RUN(after_a_deleted_group_comes_the_next_in_the_order);
}
