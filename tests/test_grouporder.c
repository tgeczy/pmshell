/*
 * TEST_GROUPORDER.C
 *   The order of the groups in the list on F6 and on the Window menu,
 *   and how many the menu shows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "group.h"
#include "grouporder.h"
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
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);
    WCHAR szEntry[128];
    int i;

    s_szList[0] = L'\0';
    for (i = 0; i < ListBox_GetCount(hwndList); i++)
    {
        ListBox_GetText(hwndList, i, szEntry);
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
    Key(VK_F4, WITH_CTRL);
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
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void SortByName(HWND hwndDlg)
{
    SendMessageW(hwndDlg, WM_COMMAND, IDM_SORT_NAME, 0);
    ReadList(hwndDlg);
    Dialog_Press(hwndDlg, IDCANCEL);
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
    Key(VK_F4, WITH_CTRL);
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
    Key(VK_F4, WITH_CTRL);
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
    CHECK(IsDlgButtonChecked(hwndDlg, IDC_ORDER_NAME));
    CHECK_INT(GetDlgItemInt(hwndDlg, IDC_MENUGROUPS, NULL, FALSE), 9);
    CheckRadioButton(hwndDlg, IDC_ORDER_NAME, IDC_ORDER_VISITS, IDC_ORDER_VISITS);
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

/* The dialog also asks where an item goes; there is nothing to sort then. */
static void LookForSort(HWND hwndDlg)
{
    CHECK(!IsWindowVisible(GetDlgItem(hwndDlg, IDC_SORT)));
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

void Tests_GroupOrder(void)
{
    Test_Suite("The order of the groups");

    RUN(by_name_is_the_order_until_the_user_wants_another);
    RUN(the_groups_opened_most_come_first_but_main_stays);
    RUN(passing_a_group_is_not_a_visit);
    RUN(a_group_with_a_new_name_keeps_its_visits);
    RUN(a_group_inside_a_renamed_one_keeps_its_visits_too);
    RUN(a_deleted_group_is_forgotten);
    RUN(the_menu_shows_as_many_groups_as_the_user_wants);
    RUN(both_are_in_the_settings_too);
    RUN(moving_an_item_has_no_sort_button);
}
