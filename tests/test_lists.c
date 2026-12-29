/*
 * TEST_LISTS.C
 *   Inside a group: the list of items, the keys that move in it, and
 *   the commands that act on the selected item.
 *
 *   Every test starts from Fixture_Reset: Main is open with the keyboard
 *   on Calculator, its first item.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "shortcut.h"
#include "sysint.h"
#include "workspace.h"

/* ---- The list itself ---- */

/* If this fails, the fault is in the fixture or the hidden desktop, not in PMShell. */
static void the_keyboard_starts_on_the_first_item_of_main(void)
{
    Fixture_Reset();

    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(SelectedItem(), L"Calculator");
    CHECK_INT(ListCount(Group(L"Main")), 4);
}

/* The window around it says which group it is; the list would say the name a second time. */
static void a_list_says_what_kind_it_is_and_its_window_the_name(void)
{
    WCHAR szTitle[32];

    Fixture_Reset();

    CHECK_STR(AccessibleName(Group(L"Main")->hwndList), L"Group");
    GetWindowTextW(Group(L"Main")->hwnd, szTitle, ARRAYSIZE(szTitle));
    CHECK_STR(szTitle, L"Main");

    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_DOWN, 0);
    CHECK_STR(AccessibleName(Results()->hwndList), L"Results");
}

/* A list is made when its group is first opened, not for every group at start. */
static void a_minimized_group_has_no_list_until_it_is_opened(void)
{
    PMGROUP *pg;

    Fixture_Reset();
    pg = Group(L"Games");

    CHECK(pg->hwndList == NULL);

    Workspace_OpenGroup(pg, -1);
    Pump();

    CHECK_INT(ListCount(pg), 2);
    CHECK_STR(Focus(), L"list of Games");
    CHECK_STR(SelectedItem(), L"Minesweeper");
}

static void a_letter_jumps_to_the_item_that_starts_with_it(void)
{
    Fixture_Reset();

    Type(L"p");
    CHECK_STR(SelectedItem(), L"Paint");
}

/* Letters typed quickly one after another are taken as the start of one name. */
static void several_letters_jump_to_the_item_that_starts_with_them(void)
{
    Fixture_Reset();

    Type(L"co");
    CHECK_STR(SelectedItem(), L"Common Pad");
}

static void home_and_end_go_to_the_first_and_last_item(void)
{
    Fixture_Reset();

    Key(VK_END, 0);
    CHECK_STR(SelectedItem(), L"Paint");

    Key(VK_HOME, 0);
    CHECK_STR(SelectedItem(), L"Calculator");
}

static void right_and_left_arrow_move_along_the_row(void)
{
    Fixture_Reset();

    Key(VK_RIGHT, 0);
    CHECK_STR(SelectedItem(), L"Common Pad");

    Key(VK_LEFT, 0);
    CHECK_STR(SelectedItem(), L"Calculator");
}

/*
 * Games has two items side by side. In a plain icon grid Down does
 * nothing there, because no item stands below; that was a dead key.
 */
static void down_and_up_arrow_step_on_where_the_grid_has_no_row_to_go_to(void)
{
    PMGROUP *pg;

    Fixture_Reset();
    pg = Group(L"Games");
    Workspace_OpenGroup(pg, 0);
    Pump();

    /* The premise: one row. If the layout ever stacks them, this test says so. */
    CHECK_INT(ListView_GetNextItem(pg->hwndList, 0, LVNI_BELOW), -1);

    Key(VK_DOWN, 0);
    CHECK_STR(SelectedItem(), L"Solitaire");

    Key(VK_DOWN, 0);
    CHECK_STR(SelectedItem(), L"Solitaire");

    Key(VK_UP, 0);
    CHECK_STR(SelectedItem(), L"Minesweeper");
}

/* ---- Commands on the selected item ---- */

static void enter_starts_the_selected_item(void)
{
    Fixture_Reset();

    Key(VK_RETURN, 0);

    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"user\\Calculator.lnk"));
    CHECK(!g_outside.fAsAdministrator);
}

static void ctrl_shift_enter_starts_it_as_administrator(void)
{
    Fixture_Reset();

    Key(VK_RETURN, WITH_CTRL | WITH_SHIFT);

    CHECK_INT(g_outside.cLaunches, 1);
    CHECK(g_outside.fAsAdministrator);
}

static void alt_enter_shows_the_properties_and_starts_nothing(void)
{
    Fixture_Reset();

    Key(VK_RETURN, WITH_ALT);

    CHECK_INT(g_outside.cProperties, 1);
    CHECK_STR(g_outside.szProperties, Fixture_Path(L"user\\Calculator.lnk"));
    CHECK_INT(g_outside.cLaunches, 0);
}

static void delete_asks_first_and_cancel_keeps_the_item(void)
{
    Fixture_Reset();
    g_outside.nAnswer = IDCANCEL;

    Key(VK_DELETE, 0);

    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Calculator") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"Main") != NULL);
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK(Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 4);
}

static void delete_with_ok_removes_the_item_and_the_list_follows(void)
{
    Fixture_Reset();
    g_outside.nAnswer = IDOK;

    Key(VK_DELETE, 0);

    CHECK_INT(g_outside.cFileOperations, 1);
    CHECK_INT(g_outside.nOperation, FILEOP_DELETE);
    CHECK(!Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 3);

    /* The keyboard is still on an item, the one that moved up. */
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(SelectedItem(), L"Common Pad");
}

static void shift_delete_deletes_the_item_for_good(void)
{
    Fixture_Reset();
    Key(VK_DELETE, WITH_SHIFT);
    CHECK(StrStrW(g_outside.szMessage, L"Calculator") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"cannot be brought back") != NULL);
    CHECK_INT(g_outside.nOperation, FILEOP_DESTROY);
    CHECK(!Fixture_Exists(L"user\\Calculator.lnk"));
}

/* An item of all users goes for everyone, and one that is there twice comes back as theirs. */
static void deleting_says_whose_start_menu_changes(void)
{
    Fixture_Reset();
    g_outside.nAnswer = IDCANCEL;
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"only your own") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"all users") == NULL);

    CHECK_STR(ListItem(Group(L"Main"), 1), L"Common Pad");
    Key(VK_RIGHT, 0);
    g_outside.nAnswer = IDCANCEL;
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"Common Pad") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"of everyone") != NULL);

    CHECK(Shortcut_Create(Fixture_Path(L"user\\Calculator.lnk"), L"notepad.exe"));
    CHECK(Shortcut_Create(Fixture_Path(L"common\\Calculator.lnk"), L"notepad.exe"));
    Workspace_Reload(NULL, FALSE);
    CHECK_INT(ListCount(Group(L"Main")), 4);
    Workspace_OpenGroup(Group(L"Main"), 0);
    g_outside.nAnswer = IDOK;
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"another one for all users") != NULL);
    CHECK(!Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 4);
    CHECK_STR(ListItem(Group(L"Main"), 0), L"Calculator");
}

static void NameItZebra(HWND hwndDlg)
{
    WCHAR szText[64];

    GetWindowTextW(hwndDlg, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Rename Program Item");
    GetDlgItemTextW(hwndDlg, IDC_NAME, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Calculator");
    Dialog_SetText(hwndDlg, IDC_NAME, L"Zebra 2.5");
    Dialog_Press(hwndDlg, IDOK);
}

/* The file keeps its extension, and the keyboard goes with the item to its new place. */
static void f2_renames_the_item_and_stays_on_it(void)
{
    Fixture_Reset();
    OnNextDialog(NameItZebra);
    Key(VK_F2, 0);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.nOperation, FILEOP_RENAME);
    CHECK(Fixture_Exists(L"user\\Zebra 2.5.lnk"));
    CHECK(!Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(SelectedItem(), L"Zebra 2.5");
}

static void NameItNotepad(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"notepad");
    Dialog_Press(hwndDlg, IDOK);
}

static void NameItInCapitals(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"CALCULATOR");
    Dialog_Press(hwndDlg, IDOK);
}

static void an_item_does_not_take_the_name_of_another_but_capitals_may_change(void)
{
    Fixture_Reset();
    OnNextDialog(NameItNotepad);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cFileOperations, 0);

    OnNextDialog(NameItInCapitals);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_STR(SelectedItem(), L"CALCULATOR");
}

/* F2 and Shift+Delete in the Find box are not for the item behind it. */
static void f2_and_shift_delete_in_the_find_box_leave_the_items_alone(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    CHECK_STR(Focus(), L"find box");
    OnNextDialog(NameItZebra);
    Key(VK_F2, 0);
    CHECK(!DialogCameUp());
    Key(VK_DELETE, WITH_SHIFT);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(g_outside.cFileOperations, 0);
}

static void NameItCalc(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"My Calculator");
    Dialog_Press(hwndDlg, IDOK);
}

static void f2_works_on_a_search_result_too(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"calc");
    Key(VK_DOWN, 0);
    CHECK_STR(Focus(), L"list of results");
    OnNextDialog(NameItCalc);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\My Calculator.lnk"));
    CHECK_STR(Focus(), L"list of results");
    CHECK(StrStrW(SelectedItem(), L"My Calculator") != NULL);
}

static void PickGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games"));
    Dialog_Press(hwndDlg, IDOK);
}

static void f8_copies_the_item_to_the_group_that_is_picked(void)
{
    Fixture_Reset();
    OnNextDialog(PickGames);

    Key(VK_F8, 0);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.nOperation, FILEOP_COPY);
    CHECK(Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK(Fixture_Exists(L"user\\Games\\Calculator.lnk"));
    CHECK_INT(Group(L"Main")->cItems, 4);
    CHECK_INT(Group(L"Games")->cItems, 3);
}

static void f7_moves_the_item_to_the_group_that_is_picked(void)
{
    Fixture_Reset();
    OnNextDialog(PickGames);

    Key(VK_F7, 0);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.nOperation, FILEOP_MOVE);
    CHECK(!Fixture_Exists(L"user\\Calculator.lnk"));
    CHECK(Fixture_Exists(L"user\\Games\\Calculator.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 3);
    CHECK_INT(Group(L"Games")->cItems, 3);
}

static void a_group_that_gets_an_item_keeps_the_one_that_was_chosen(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 1);
    CHECK_STR(SelectedItem(), L"Solitaire");
    Workspace_OpenGroup(Group(L"Main"), 0);
    OnNextDialog(PickGames);
    Key(VK_F7, 0);
    CHECK(DialogCameUp());
    Workspace_OpenGroup(Group(L"Games"), -1);
    CHECK_STR(SelectedItem(), L"Solitaire");
}

static void LookAtTargetsAndCancel(HWND hwndDlg)
{
    CHECK(!Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Main"));
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Accessories"));
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Tools, Deep"));
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_GROUPS), 5);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void the_move_dialog_leaves_out_the_group_the_item_is_in_and_cancel_moves_nothing(void)
{
    Fixture_Reset();
    OnNextDialog(LookAtTargetsAndCancel);

    Key(VK_F7, 0);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK(Fixture_Exists(L"user\\Calculator.lnk"));
}

/* ---- A new item ---- */

static void FillInNewItem(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"My Tool");
    Dialog_SetText(hwndDlg, IDC_COMMAND, L"no-such-program.exe /quiet");
    Dialog_Press(hwndDlg, IDOK);
}

/* This one writes a real shortcut file, through the shell, into the test Start Menu. */
static void ctrl_n_makes_a_new_item_in_the_current_group_and_selects_it(void)
{
    Fixture_Reset();
    OnNextDialog(FillInNewItem);

    Key('N', WITH_CTRL);

    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\My Tool.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 5);
    CHECK_STR(SelectedItem(), L"My Tool");
    CHECK_STR(Focus(), L"list of Main");
}

static void LeaveTheCommandEmpty(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"Nameless Thing");
    Dialog_Press(hwndDlg, IDOK);

    /* The dialog said why and stayed open. */
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(IsWindow(hwndDlg));

    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_new_item_with_no_command_line_is_refused(void)
{
    Fixture_Reset();
    OnNextDialog(LeaveTheCommandEmpty);

    Key('N', WITH_CTRL);

    CHECK(DialogCameUp());
    CHECK(!Fixture_Exists(L"user\\Nameless Thing.lnk"));
    CHECK_INT(ListCount(Group(L"Main")), 4);
}

void Tests_Lists(void)
{
    Test_Suite("Inside a group");

    RUN(the_keyboard_starts_on_the_first_item_of_main);
    RUN(a_list_says_what_kind_it_is_and_its_window_the_name);
    RUN(a_minimized_group_has_no_list_until_it_is_opened);
    RUN(a_letter_jumps_to_the_item_that_starts_with_it);
    RUN(several_letters_jump_to_the_item_that_starts_with_them);
    RUN(home_and_end_go_to_the_first_and_last_item);
    RUN(right_and_left_arrow_move_along_the_row);
    RUN(down_and_up_arrow_step_on_where_the_grid_has_no_row_to_go_to);
    RUN(enter_starts_the_selected_item);
    RUN(ctrl_shift_enter_starts_it_as_administrator);
    RUN(alt_enter_shows_the_properties_and_starts_nothing);
    RUN(delete_asks_first_and_cancel_keeps_the_item);
    RUN(delete_with_ok_removes_the_item_and_the_list_follows);
    RUN(shift_delete_deletes_the_item_for_good);
    RUN(deleting_says_whose_start_menu_changes);
    RUN(f2_renames_the_item_and_stays_on_it);
    RUN(an_item_does_not_take_the_name_of_another_but_capitals_may_change);
    RUN(f2_and_shift_delete_in_the_find_box_leave_the_items_alone);
    RUN(f2_works_on_a_search_result_too);
    RUN(f8_copies_the_item_to_the_group_that_is_picked);
    RUN(f7_moves_the_item_to_the_group_that_is_picked);
    RUN(a_group_that_gets_an_item_keeps_the_one_that_was_chosen);
    RUN(the_move_dialog_leaves_out_the_group_the_item_is_in_and_cancel_moves_nothing);
    RUN(ctrl_n_makes_a_new_item_in_the_current_group_and_selects_it);
    RUN(a_new_item_with_no_command_line_is_refused);
}
