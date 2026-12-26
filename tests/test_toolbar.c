/*
 * TEST_TOOLBAR.C
 *   The bar under the menu and the Tab key that goes round the window,
 *   and the commands of the menu that have no other home.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "settings.h"

static void CancelTheDialog(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* ---- Tab ---- */

/* The frame is not a dialog, so Windows gives it no Tab key; PMShell does. */
static void tab_goes_from_the_list_to_the_button_to_the_find_box_and_back(void)
{
    Fixture_Reset();

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"groups button");

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"find box");

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"list of Main");
}

static void shift_tab_goes_the_other_way_round(void)
{
    Fixture_Reset();

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"find box");

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"groups button");

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
}

static void tab_works_from_a_minimized_group_too(void)
{
    Fixture_Reset();
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"workspace");

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"groups button");

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"workspace");
}

/* ---- The button ---- */

static void the_button_says_what_it_does_and_which_key_does_the_same(void)
{
    WCHAR szText[64];

    Fixture_Reset();

    GetWindowTextW(GetDlgItem(g_hwndFrame, IDM_WINDOW_GROUPS), szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Show all groups, F6");
}

/* Enter is the key of Open everywhere else; on the button it presses the button. */
static void enter_on_the_button_shows_the_groups_and_starts_no_item(void)
{
    Fixture_Reset();
    Key(VK_TAB, 0);
    OnNextDialog(CancelTheDialog);

    Key(VK_RETURN, 0);

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cLaunches, 0);
}

static void space_on_the_button_shows_the_groups(void)
{
    Fixture_Reset();
    Key(VK_TAB, 0);
    OnNextDialog(CancelTheDialog);

    Key(VK_SPACE, 0);

    CHECK(DialogCameUp());
}

static void item_commands_do_nothing_while_the_keyboard_is_on_the_button(void)
{
    Fixture_Reset();
    Key(VK_TAB, 0);

    Key(VK_F7, 0);
    Key(VK_F8, 0);
    Key(VK_DELETE, 0);
    Key(VK_RETURN, WITH_ALT);

    CHECK_INT(g_outside.cStrayDialogs, 0);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(g_outside.cProperties, 0);
    CHECK_STR(Focus(), L"groups button");
}

/* ---- Other commands ---- */

/* A key that does nothing and says nothing is a fault for someone who cannot see why. */
static void a_command_that_needs_an_item_says_so_when_there_is_none(void)
{
    Fixture_Reset();
    Key(VK_F4, WITH_CTRL);

    Key(VK_F7, 0);
    CHECK_INT(g_outside.cMessages, 1);

    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 2);

    Key(VK_RETURN, WITH_ALT);
    CHECK_INT(g_outside.cMessages, 3);

    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_INT(g_outside.cStrayDialogs, 0);
}

static void f1_shows_the_list_of_keys(void)
{
    Fixture_Reset();

    Key(VK_F1, 0);

    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"F6") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"Ctrl+F") != NULL);
}

static void ctrl_r_shows_the_run_dialog(void)
{
    Fixture_Reset();

    Key('R', WITH_CTRL);

    CHECK_INT(g_outside.cRunDialogs, 1);
}

static void minimize_on_use_puts_pmshell_away_when_it_starts_a_program(void)
{
    Fixture_Reset();

    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_OPTIONS_MINONRUN, 0);
    CHECK(g_settings.fMinOnRun);

    Key(VK_RETURN, 0);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK(IsIconic(g_hwndFrame));

    ShowWindow(g_hwndFrame, SW_RESTORE);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_OPTIONS_MINONRUN, 0);
    CHECK(!g_settings.fMinOnRun);
    Pump();
}

void Tests_Toolbar(void)
{
    Test_Suite("The bar, the Tab key and the menu");

    RUN(tab_goes_from_the_list_to_the_button_to_the_find_box_and_back);
    RUN(shift_tab_goes_the_other_way_round);
    RUN(tab_works_from_a_minimized_group_too);
    RUN(the_button_says_what_it_does_and_which_key_does_the_same);
    RUN(enter_on_the_button_shows_the_groups_and_starts_no_item);
    RUN(space_on_the_button_shows_the_groups);
    RUN(item_commands_do_nothing_while_the_keyboard_is_on_the_button);
    RUN(a_command_that_needs_an_item_says_so_when_there_is_none);
    RUN(f1_shows_the_list_of_keys);
    RUN(ctrl_r_shows_the_run_dialog);
    RUN(minimize_on_use_puts_pmshell_away_when_it_starts_a_program);
}
