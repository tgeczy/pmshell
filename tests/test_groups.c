/*
 * TEST_GROUPS.C
 *   Between the groups: going from one to another, minimized groups,
 *   the list of all groups, new groups, and reading the Start Menu again.
 *
 *   Every test starts from Fixture_Reset: Main is open and current, the
 *   other five groups are minimized. By name they come in the order
 *   Main, Accessories, Empty, Games, Shared, "Tools, Deep".
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "group.h"
#include "workspace.h"

/* ---- Minimized groups ---- */

/*
 * Puts the keyboard on a minimized group whose place is known: Main is
 * minimized and stays current, and one step on is Accessories. Ctrl+F6
 * will not do for this, because it follows the order the windows lie in,
 * which depends on what went before.
 */
static void GoToMinimizedMain(void)
{
    Key(VK_F4, WITH_CTRL);
}

static void GoToMinimizedAccessories(void)
{
    GoToMinimizedMain();
    Key(VK_DOWN, 0);
}

/*
 * Windows gives a minimized window no keyboard; the MDI client keeps it.
 * That pane has no name of its own, so PMShell lends it the group's, or
 * a screen reader would say "Workspace" for every group alike.
 */
static void ctrl_f6_goes_to_another_group_and_the_workspace_says_its_name(void)
{
    WCHAR szExpected[MAX_PATH];

    Fixture_Reset();

    Key(VK_F6, WITH_CTRL);

    CHECK(lstrcmpW(ActiveGroup(), L"Main") != 0);
    CHECK_STR(Focus(), L"workspace");

    wnsprintfW(szExpected, ARRAYSIZE(szExpected), L"%s, minimized group", ActiveGroup());
    CHECK_STR(AccessibleName(g_hwndMDI), szExpected);
}

static void ctrl_f6_comes_round_to_the_first_group_again(void)
{
    int i;

    Fixture_Reset();

    for (i = 0; i < 6; i++)
        Key(VK_F6, WITH_CTRL);

    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
}

static void enter_on_a_minimized_group_opens_it_and_starts_nothing(void)
{
    Fixture_Reset();
    GoToMinimizedAccessories();
    CHECK_STR(ActiveGroup(), L"Accessories");

    Key(VK_RETURN, 0);

    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"list of Accessories");
    CHECK_STR(SelectedItem(), L"Character Map");
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_NORMAL);
    CHECK_INT(g_outside.cLaunches, 0);
}

/* These would be dead keys: the MDI client does nothing with them. */
static void on_a_minimized_group_the_arrows_go_to_the_groups_beside_it(void)
{
    Fixture_Reset();
    GoToMinimizedMain();

    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Accessories, minimized group");

    Key(VK_RIGHT, 0);
    CHECK_STR(ActiveGroup(), L"Empty");

    Key(VK_UP, 0);
    CHECK_STR(ActiveGroup(), L"Accessories");

    Key(VK_LEFT, 0);
    CHECK_STR(ActiveGroup(), L"Main");

    /* At the first group the arrow stops; it does not go round. */
    Key(VK_LEFT, 0);
    CHECK_STR(ActiveGroup(), L"Main");
}

static void on_a_minimized_group_a_letter_goes_to_the_next_group_that_starts_with_it(void)
{
    Fixture_Reset();
    GoToMinimizedMain();

    Type(L"s");
    CHECK_STR(ActiveGroup(), L"Shared");

    Type(L"t");
    CHECK_STR(ActiveGroup(), L"Tools, Deep");

    /* Round to the start again. */
    Type(L"e");
    CHECK_STR(ActiveGroup(), L"Empty");
}

static void on_a_minimized_group_home_and_end_go_to_the_first_and_last_group(void)
{
    Fixture_Reset();
    GoToMinimizedAccessories();

    Key(VK_END, 0);
    CHECK_STR(ActiveGroup(), L"Tools, Deep");
    CHECK_STR(Focus(), L"workspace");

    Key(VK_HOME, 0);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Main, minimized group");
}

/* From a minimized group to one that is open: the keyboard goes into its list. */
static void arriving_at_an_open_group_puts_the_keyboard_in_its_list(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);
    Pump();
    GoToMinimizedMain();

    Key(VK_DOWN, 0);

    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"list of Accessories");
}

/* Left to itself the MDI client makes the next group current instead. */
static void ctrl_f4_minimizes_the_group_and_stays_on_it(void)
{
    Fixture_Reset();

    Key(VK_F4, WITH_CTRL);

    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_INT(GroupWnd_GetState(Group(L"Main")), GS_MINIMIZED);
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Main, minimized group");

    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of Main");
}

/* ---- The list of all groups ---- */

static void LookAtAllGroupsAndPickGames(HWND hwndDlg)
{
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_GROUPS), 6);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Main, current");
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Accessories, open"));
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Empty, minimized"));
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Tools, Deep, minimized"));

    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    Dialog_Press(hwndDlg, IDOK);
}

static void f6_lists_every_group_with_how_it_stands_and_opens_the_one_picked(void)
{
    Fixture_Reset();

    /* One more open group, to see all three states in the list. */
    Workspace_OpenGroup(Group(L"Accessories"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);
    Pump();

    OnNextDialog(LookAtAllGroupsAndPickGames);
    Key(VK_F6, 0);

    CHECK(DialogCameUp());
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK_INT(GroupWnd_GetState(Group(L"Games")), GS_NORMAL);
    CHECK_STR(Focus(), L"list of Games");
}

static void CancelTheDialog(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void escape_from_the_list_of_groups_changes_nothing(void)
{
    Fixture_Reset();
    OnNextDialog(CancelTheDialog);

    Key(VK_F6, 0);

    CHECK(DialogCameUp());
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_INT(GroupWnd_GetState(Group(L"Games")), GS_MINIMIZED);
}

/* ---- New groups ---- */

static void NameTheGroupWork(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"  Work ");
    Dialog_Press(hwndDlg, IDOK);
}

static void ctrl_shift_n_makes_a_new_group_and_opens_it(void)
{
    Fixture_Reset();
    OnNextDialog(NameTheGroupWork);

    Key('N', WITH_CTRL | WITH_SHIFT);

    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\Work"));
    CHECK(Group(L"Work") != NULL);
    CHECK_STR(ActiveGroup(), L"Work");
    CHECK_INT(GroupWnd_GetState(Group(L"Work")), GS_NORMAL);
    CHECK_INT(g_model.cGroups, 7);
}

static void TryABadNameThenGiveUp(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"this/that");
    Dialog_Press(hwndDlg, IDOK);

    /* The dialog said why and stayed open. */
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(IsWindow(hwndDlg));

    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_group_name_that_cannot_be_a_folder_is_refused(void)
{
    Fixture_Reset();
    OnNextDialog(TryABadNameThenGiveUp);

    Key('N', WITH_CTRL | WITH_SHIFT);

    CHECK(DialogCameUp());
    CHECK_INT(g_model.cGroups, 6);
}

static void NameTheGroupGames(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"games");
    Dialog_Press(hwndDlg, IDOK);
}

static void a_second_group_of_the_same_name_is_refused(void)
{
    Fixture_Reset();
    OnNextDialog(NameTheGroupGames);

    Key('N', WITH_CTRL | WITH_SHIFT);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"games") != NULL);
    CHECK_INT(g_model.cGroups, 6);
}

/* ---- Another name, and deleting ---- */

static void GoToMinimized(const WCHAR *pszName)
{
    GoToMinimizedMain();
    while (lstrcmpW(ActiveGroup(), pszName) != 0 && lstrcmpW(ActiveGroup(), L"Tools, Deep") != 0)
        Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), pszName);
}

static void delete_on_a_minimized_group_deletes_it_after_asking(void)
{
    Fixture_Reset();
    GoToMinimized(L"Games");
    g_outside.nAnswer = IDCANCEL;
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Games") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"shared") == NULL);
    CHECK(Fixture_Exists(L"user\\Games"));
    CHECK_INT(g_outside.cFileOperations, 0);

    Key(VK_DELETE, 0);
    CHECK(!Fixture_Exists(L"user\\Games"));
    CHECK(Group(L"Games") == NULL);

    /* On to the one beside it, still minimized, and it says its name. */
    CHECK_STR(ActiveGroup(), L"Shared");
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Shared, minimized group");
}

static void a_group_all_users_share_is_deleted_only_after_saying_so(void)
{
    Fixture_Reset();
    GoToMinimized(L"Accessories");
    g_outside.nAnswer = IDCANCEL;
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"shared") != NULL);
    CHECK(Fixture_Exists(L"common\\Accessories"));

    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cFileOperations, 2);
    CHECK(!Fixture_Exists(L"common\\Accessories"));
    CHECK(!Fixture_Exists(L"user\\Accessories"));
}

/* What Windows does not allow for the shared one leaves the user's own alone too. */
static void a_shared_group_that_cannot_be_deleted_stays_whole(void)
{
    Fixture_Reset();
    GoToMinimized(L"Accessories");
    g_outside.fFileOperationFails = TRUE;
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cFileOperations, 1);
    CHECK(Fixture_Exists(L"user\\Accessories\\Character Map.lnk"));
    CHECK_STR(ActiveGroup(), L"Accessories");
}

static void main_and_startup_stay_and_so_does_a_group_with_groups_in_it(void)
{
    Fixture_Reset();
    CHECK(CreateDirectoryW(Fixture_Path(L"user\\Startup"), NULL));
    CHECK(CreateDirectoryW(Fixture_Path(L"user\\Games\\Old"), NULL));
    Key(VK_F5, 0);

    GoToMinimizedMain();
    Key(VK_DELETE, 0);
    Key(VK_RETURN, WITH_ALT);
    CHECK_INT(g_outside.cMessages, 2);
    CHECK(Fixture_Exists(L"user\\Notepad.lnk"));

    Type(L"g");
    CHECK_STR(ActiveGroup(), L"Games");
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 3);
    CHECK(StrStrW(g_outside.szMessage, L"Games, Old") != NULL);

    Workspace_Reload(L"Startup", FALSE);
    CHECK_STR(ActiveGroup(), L"Startup");
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 4);
    CHECK(Fixture_Exists(L"user\\Startup"));
    CHECK_INT(g_outside.cFileOperations, 0);
}

/* The group is open but there is no item the key could mean. */
static void delete_in_an_empty_group_is_about_the_group(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Empty"), -1);
    Key(VK_DELETE, 0);
    CHECK(!Fixture_Exists(L"user\\Empty"));
    CHECK(Group(L"Empty") == NULL);
}

static void NameItPlay(HWND hwndDlg)
{
    WCHAR szText[64];

    GetWindowTextW(hwndDlg, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Program Group Properties");
    GetDlgItemTextW(hwndDlg, IDC_NAME, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Accessories");
    Dialog_SetText(hwndDlg, IDC_NAME, L"Play");
    Dialog_Press(hwndDlg, IDOK);
}

static void alt_enter_on_a_minimized_group_gives_it_another_name(void)
{
    Fixture_Reset();
    GoToMinimized(L"Accessories");
    OnNextDialog(NameItPlay);
    Key(VK_RETURN, WITH_ALT);

    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\Play\\Character Map.lnk"));
    CHECK(Fixture_Exists(L"common\\Play\\Wordpad.lnk"));
    CHECK(!Fixture_Exists(L"user\\Accessories"));
    CHECK_STR(ActiveGroup(), L"Play");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Play, minimized group");
}

static void NameItInCapitals(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"DEEP");
    Dialog_Press(hwndDlg, IDOK);
}

static void a_group_inside_another_keeps_its_place_and_capitals_may_change(void)
{
    Fixture_Reset();
    GoToMinimized(L"Tools, Deep");
    OnNextDialog(NameItInCapitals);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_STR(ActiveGroup(), L"Tools, DEEP");
}

static void a_name_another_group_has_is_refused(void)
{
    Fixture_Reset();
    GoToMinimized(L"Accessories");
    OnNextDialog(NameTheGroupGames);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_STR(ActiveGroup(), L"Accessories");
}

/* Accessories and the like: another name on disk would not be shown. */
static void a_group_that_windows_names_itself_is_not_renamed(void)
{
    Fixture_Reset();
    CHECK(WritePrivateProfileStringW(L".ShellClassInfo", L"LocalizedResourceName",
        L"@shell32.dll,-21761", Fixture_Path(L"user\\Games\\desktop.ini")));
    GoToMinimized(L"Games");
    OnNextDialog(CancelTheDialog);
    Key(VK_RETURN, WITH_ALT);
    CHECK(!DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Games") != NULL);
}

static UINT s_idFirstInMenu;

/* A menu holds the program up until it is closed. */
static void CALLBACK CloseMenu(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    HWND hwndMenu = FindWindowW(L"#32768", NULL);

    (void)uMsg;
    (void)dwTime;
    KillTimer(hwnd, idTimer);
    if (hwndMenu != NULL)
        s_idFirstInMenu = GetMenuItemID((HMENU)SendMessageW(hwndMenu, 0x01E1 /* MN_GETHMENU */, 0, 0), 2);
    EndMenu();
}

static void the_applications_key_on_a_minimized_group_opens_its_menu(void)
{
    Fixture_Reset();
    GoToMinimized(L"Games");
    s_idFirstInMenu = 0;
    SetTimer(NULL, 0, 200, CloseMenu);
    SendMessageW(g_hwndMDI, WM_CONTEXTMENU, (WPARAM)g_hwndMDI, -1);
    CHECK_INT(s_idFirstInMenu, IDM_FILE_DELETE);
}

static int s_cToldFocus;

static void CALLBACK OnToldFocus(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject,
    LONG idChild, DWORD idThread, DWORD dwTime)
{
    (void)hHook;
    (void)dwEvent;
    (void)idThread;
    (void)dwTime;
    if (hwnd == g_hwndMDI && idObject == OBJID_CLIENT && idChild == CHILDID_SELF)
        s_cToldFocus++;
}

/*
 * Found by ear: a menu was closed, and the arrow keys went from group to
 * group without a word. NVDA had gone to the icon, and heard no more of
 * the names the workspace was given.
 */
static void after_a_menu_a_screen_reader_is_told_where_the_keyboard_is(void)
{
    HWINEVENTHOOK hHook;

    Fixture_Reset();
    GoToMinimized(L"Games");
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, OnToldFocus,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    CHECK(hHook != NULL);

    s_cToldFocus = 0;
    SetTimer(NULL, 0, 200, CloseMenu);
    SendMessageW(g_hwndMDI, WM_CONTEXTMENU, (WPARAM)g_hwndMDI, -1);
    Pump();
    CHECK_INT(s_cToldFocus, 1);
    CHECK_STR(AccessibleName(g_hwndMDI), L"Games, minimized group");

    /* In an open group the list tells it by itself. */
    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of Games");
    s_cToldFocus = 0;
    SendMessageW(g_hwndFrame, WM_EXITMENULOOP, FALSE, 0);
    Pump();
    CHECK_INT(s_cToldFocus, 0);

    UnhookWinEvent(hHook);
}

/* ---- Reading the Start Menu again ---- */

static void f5_picks_up_what_changed_on_disk_and_keeps_the_user_where_they_were(void)
{
    Fixture_Reset();

    CHECK(Fixture_MakeFile(L"user\\Games\\Chess.lnk"));
    CreateDirectoryW(Fixture_Path(L"user\\Fresh"), NULL);
    CHECK(Fixture_MakeFile(L"user\\Fresh\\New Thing.lnk"));
    DeleteFileW(Fixture_Path(L"user\\Paint.lnk"));

    Key(VK_F5, 0);

    CHECK_INT(Group(L"Games")->cItems, 3);
    CHECK(Group(L"Fresh") != NULL);
    CHECK_INT(g_model.cGroups, 7);
    CHECK_INT(ListCount(Group(L"Main")), 3);

    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
    CHECK_INT(GroupWnd_GetState(Group(L"Games")), GS_MINIMIZED);
}

/* A group that was open before the reading is open after it. */
static void f5_leaves_every_group_as_it_stood(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Shared"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);
    Pump();

    Key(VK_F5, 0);

    CHECK_INT(GroupWnd_GetState(Group(L"Shared")), GS_NORMAL);
    CHECK_INT(GroupWnd_GetState(Group(L"Main")), GS_NORMAL);
    CHECK_INT(GroupWnd_GetState(Group(L"Empty")), GS_MINIMIZED);
}

void Tests_Groups(void)
{
    Test_Suite("Between the groups");

    RUN(ctrl_f6_goes_to_another_group_and_the_workspace_says_its_name);
    RUN(ctrl_f6_comes_round_to_the_first_group_again);
    RUN(enter_on_a_minimized_group_opens_it_and_starts_nothing);
    RUN(on_a_minimized_group_the_arrows_go_to_the_groups_beside_it);
    RUN(on_a_minimized_group_a_letter_goes_to_the_next_group_that_starts_with_it);
    RUN(on_a_minimized_group_home_and_end_go_to_the_first_and_last_group);
    RUN(arriving_at_an_open_group_puts_the_keyboard_in_its_list);
    RUN(ctrl_f4_minimizes_the_group_and_stays_on_it);
    RUN(f6_lists_every_group_with_how_it_stands_and_opens_the_one_picked);
    RUN(escape_from_the_list_of_groups_changes_nothing);
    RUN(ctrl_shift_n_makes_a_new_group_and_opens_it);
    RUN(a_group_name_that_cannot_be_a_folder_is_refused);
    RUN(a_second_group_of_the_same_name_is_refused);
    RUN(delete_on_a_minimized_group_deletes_it_after_asking);
    RUN(a_group_all_users_share_is_deleted_only_after_saying_so);
    RUN(a_shared_group_that_cannot_be_deleted_stays_whole);
    RUN(main_and_startup_stay_and_so_does_a_group_with_groups_in_it);
    RUN(delete_in_an_empty_group_is_about_the_group);
    RUN(alt_enter_on_a_minimized_group_gives_it_another_name);
    RUN(a_group_inside_another_keeps_its_place_and_capitals_may_change);
    RUN(a_name_another_group_has_is_refused);
    RUN(a_group_that_windows_names_itself_is_not_renamed);
    RUN(the_applications_key_on_a_minimized_group_opens_its_menu);
    RUN(after_a_menu_a_screen_reader_is_told_where_the_keyboard_is);
    RUN(f5_picks_up_what_changed_on_disk_and_keeps_the_user_where_they_were);
    RUN(f5_leaves_every_group_as_it_stood);
}
