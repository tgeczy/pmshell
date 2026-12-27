/*
 * TEST_SEARCH.C
 *   The search box and the window of its results.
 *
 *   In the fixture's Start Menu three names hold "note": Notepad in
 *   Main and Notes Helper in Accessories begin with it, Shared Notes in
 *   Shared has it further in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "workspace.h"
#include "search.h"

/* The status is told once the typing has rested; the tests do not wait for the clock. */
static void LetTheTypingRest(void)
{
    Search_OnTimer(IDT_FINDSTATUS);
}

/* If this fails, held modifier keys do not reach the program: a fault of the fixture. */
static void ctrl_f_goes_to_the_find_box(void)
{
    Fixture_Reset();

    Key('F', WITH_CTRL);

    CHECK_STR(Focus(), L"find box");
    CHECK_STR(AccessibleName(GetDlgItem(g_hwndFrame, IDC_FINDTEXT)), L"Find a program");
}

/* ---- While typing ---- */

/* A new window takes the keyboard, so none may open while the user is still typing. */
static void typing_tells_the_best_match_and_the_keyboard_stays_in_the_box(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);

    Type(L"note");
    LetTheTypingRest();

    CHECK_STR(FindBoxStatus(), L"Notepad, Main, 1 of 3");
    CHECK_STR(Focus(), L"find box");
    CHECK(Results() == NULL);
    CHECK_STR(ActiveGroup(), L"Main");
}

static void the_status_follows_each_further_letter(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);

    Type(L"notes");
    LetTheTypingRest();
    CHECK_STR(FindBoxStatus(), L"Notes Helper, Accessories, 1 of 2");

    Type(L"x");
    LetTheTypingRest();
    CHECK_STR(FindBoxStatus(), L"No match");

    Type(L"\b");
    LetTheTypingRest();
    CHECK_STR(FindBoxText(), L"notes");
    CHECK_STR(FindBoxStatus(), L"Notes Helper, Accessories, 1 of 2");
}

static void the_search_does_not_mind_capital_letters(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);

    Type(L"PAINT");
    LetTheTypingRest();

    CHECK_STR(FindBoxStatus(), L"Paint, Main, 1 of 1");
}

/* ---- Going to the results ---- */

static void enter_shows_the_results_with_the_names_that_begin_with_the_text_first(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");

    Key(VK_RETURN, 0);

    CHECK(Results() != NULL);
    CHECK_STR(Focus(), L"list of results");
    CHECK_INT(ListCount(Results()), 3);
    CHECK_STR(ListItem(Results(), 0), L"Notepad, Main");
    CHECK_STR(ListItem(Results(), 1), L"Notes Helper, Accessories");
    CHECK_STR(ListItem(Results(), 2), L"Shared Notes, Shared");
    CHECK_STR(SelectedItem(), L"Notepad, Main");
    CHECK_INT(g_outside.cLaunches, 0);
}

static void down_arrow_and_tab_go_to_the_results_as_well(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_DOWN, 0);
    CHECK_STR(Focus(), L"list of results");

    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"list of results");
}

static void enter_on_a_result_starts_that_item(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);
    Key(VK_END, 0);

    Key(VK_RETURN, 0);

    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"common\\Shared\\Shared Notes.lnk"));
}

static WCHAR s_szOffered[MAX_PATH];

static void ReadTheNameOffered(HWND hwndDlg)
{
    GetDlgItemTextW(hwndDlg, IDC_NAME, s_szOffered, ARRAYSIZE(s_szOffered));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void f2_on_a_result_offers_the_name_without_that_of_the_group(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);
    Key(VK_END, 0);

    OnNextDialog(ReadTheNameOffered);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK_STR(s_szOffered, L"Shared Notes");
}

static void enter_with_no_match_says_so_and_stays_in_the_box(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"zzz");

    Key(VK_RETURN, 0);

    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"zzz") != NULL);
    CHECK(Results() == NULL);
    CHECK_STR(Focus(), L"find box");
}

/* The results follow the typing once they are shown, and the keyboard does not move. */
static void results_that_are_shown_follow_the_typing(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);

    Key('F', WITH_CTRL);
    Key(VK_END, 0);
    Type(L"s");

    CHECK_STR(FindBoxText(), L"notes");
    CHECK_STR(Focus(), L"find box");
    CHECK_INT(ListCount(Results()), 2);
    CHECK_STR(ListItem(Results(), 0), L"Notes Helper, Accessories");
}

/* ---- Leaving ---- */

static void escape_leaves_the_results_and_goes_back_to_the_group_before(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);

    Key(VK_ESCAPE, 0);

    CHECK(Results() == NULL);
    CHECK_STR(FindBoxText(), L"");
    CHECK_STR(FindBoxStatus(), L"");
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
}

static void escape_in_the_box_empties_it_and_goes_back_to_the_group(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"pai");

    Key(VK_ESCAPE, 0);

    CHECK_STR(FindBoxText(), L"");
    CHECK_STR(Focus(), L"list of Main");
}

/* The results point into the groups; a new reading replaces the groups under them. */
static void reading_the_start_menu_again_closes_the_results(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);

    Key(VK_F5, 0);

    CHECK(Results() == NULL);
    CHECK_STR(FindBoxText(), L"");
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
}

/* ---- Commands on a result ---- */

static void deleting_a_result_removes_it_from_the_results_and_from_its_group(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);
    g_outside.nAnswer = IDOK;

    Key(VK_DELETE, 0);

    CHECK(StrStrW(g_outside.szMessage, L"Main") != NULL);
    CHECK(!Fixture_Exists(L"user\\Notepad.lnk"));
    CHECK_INT(ListCount(Results()), 2);
    CHECK_STR(ListItem(Results(), 0), L"Notes Helper, Accessories");
    CHECK_INT(Group(L"Main")->cItems, 3);
}

/* ---- The box is a text box first ---- */

/*
 * Delete, F7, F8 and Alt+Enter are commands on the selected item. With
 * the keyboard in the box they must not act on the item of the group
 * behind it, which the user is not looking at.
 */
static void item_commands_do_nothing_while_the_keyboard_is_in_the_box(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"x");

    Key(VK_F7, 0);
    Key(VK_F8, 0);
    Key(VK_DELETE, 0);
    Key(VK_RETURN, WITH_ALT);
    Key(VK_RETURN, WITH_CTRL | WITH_SHIFT);

    CHECK_INT(g_outside.cStrayDialogs, 0);
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_INT(g_outside.cProperties, 0);
    CHECK_INT(g_outside.cLaunches, 0);
    CHECK(Fixture_Exists(L"user\\Calculator.lnk"));
}

static void delete_in_the_box_deletes_a_letter(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"ab");

    Key(VK_HOME, 0);
    Key(VK_DELETE, 0);

    CHECK_STR(FindBoxText(), L"b");
    CHECK_INT(g_outside.cMessages, 0);
}

/* The time to tell it came while the keyboard was elsewhere. */
static void back_in_the_box_the_status_is_that_of_the_text(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    LetTheTypingRest();
    CHECK_STR(FindBoxStatus(), L"Notepad, Main, 1 of 3");
    Type(L"p");
    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"actions");
    LetTheTypingRest();
    Key('F', WITH_CTRL);
    Sleep(450);
    Pump();
    CHECK_STR(FindBoxStatus(), L"Notepad, Main, 1 of 1");
}

static void escape_goes_back_to_where_the_last_search_began(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_RETURN, 0);
    Workspace_VisitGroup(Group(L"Games"));
    Key('F', WITH_CTRL);
    Type(L"paint");
    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of results");
    Key(VK_ESCAPE, 0);
    CHECK_STR(ActiveGroup(), L"Games");
}

void Tests_Search(void)
{
    Test_Suite("Search");

    RUN(ctrl_f_goes_to_the_find_box);
    RUN(typing_tells_the_best_match_and_the_keyboard_stays_in_the_box);
    RUN(the_status_follows_each_further_letter);
    RUN(the_search_does_not_mind_capital_letters);
    RUN(enter_shows_the_results_with_the_names_that_begin_with_the_text_first);
    RUN(down_arrow_and_tab_go_to_the_results_as_well);
    RUN(enter_on_a_result_starts_that_item);
    RUN(f2_on_a_result_offers_the_name_without_that_of_the_group);
    RUN(enter_with_no_match_says_so_and_stays_in_the_box);
    RUN(results_that_are_shown_follow_the_typing);
    RUN(escape_leaves_the_results_and_goes_back_to_the_group_before);
    RUN(escape_in_the_box_empties_it_and_goes_back_to_the_group);
    RUN(reading_the_start_menu_again_closes_the_results);
    RUN(deleting_a_result_removes_it_from_the_results_and_from_its_group);
    RUN(item_commands_do_nothing_while_the_keyboard_is_in_the_box);
    RUN(delete_in_the_box_deletes_a_letter);
    RUN(back_in_the_box_the_status_is_that_of_the_text);
    RUN(escape_goes_back_to_where_the_last_search_began);
}
