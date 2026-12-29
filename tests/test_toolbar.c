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
#include "actions.h"
#include "settings.h"
#include "workspace.h"
#include "switcher.h"

#include <oleacc.h>

static void CancelTheDialog(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* ---- The actions ---- */

static WCHAR s_szHeard[64];

/* What a screen reader is told when the keyboard goes to a button of the toolbar. */
static void CALLBACK OnFocusEvent(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject,
    LONG idChild, DWORD idThread, DWORD dwTime)
{
    IAccessible *pacc;
    VARIANT varChild;
    BSTR bstr = NULL;

    (void)hHook;
    (void)dwEvent;
    (void)idThread;
    (void)dwTime;

    if (hwnd != GetDlgItem(g_hwndFrame, IDC_ACTIONS) || idChild == CHILDID_SELF ||
        FAILED(AccessibleObjectFromEvent(hwnd, (DWORD)idObject, (DWORD)idChild, &pacc, &varChild)))
        return;

    if (SUCCEEDED(IAccessible_get_accName(pacc, varChild, &bstr)) && bstr != NULL)
    {
        lstrcpynW(s_szHeard, bstr, ARRAYSIZE(s_szHeard));
        SysFreeString(bstr);
    }
    IAccessible_Release(pacc);
}

static const WCHAR *HeardAfter(UINT vkKey)
{
    s_szHeard[0] = L'\0';
    Key(vkKey, 0);
    Pump();
    return s_szHeard;
}

static void the_arrows_go_round_the_main_actions_and_each_is_heard(void)
{
    HWINEVENTHOOK hHook;

    Fixture_Reset();
    Actions_ShowTray(TRUE);
    CHECK_STR(AccessibleName(GetDlgItem(g_hwndFrame, IDC_ACTIONS)), L"Actions");
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, OnFocusEvent,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);

    Key(VK_TAB, 0);
    CHECK_STR(HeardAfter(VK_TAB), L"Tray");
    CHECK_STR(HeardAfter(VK_RIGHT), L"Notifications");
    CHECK_STR(HeardAfter(VK_DOWN), L"Task List");
    CHECK_STR(HeardAfter(VK_RIGHT), L"Main");
    CHECK_STR(HeardAfter(VK_RIGHT), L"Tray");
    CHECK_STR(HeardAfter(VK_UP), L"Main");
    CHECK_STR(HeardAfter(VK_LEFT), L"Task List");

    /* Tab leaves and comes back to the same button. */
    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"find box");
    s_szHeard[0] = L'\0';
    Key(VK_TAB, WITH_SHIFT);
    Pump();
    CHECK_STR(s_szHeard, L"Task List");
    UnhookWinEvent(hHook);
}

static WCHAR s_szDialog[64];

static void NoteTitleAndClose(HWND hwndDlg)
{
    GetWindowTextW(hwndDlg, s_szDialog, ARRAYSIZE(s_szDialog));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void enter_and_space_press_the_action_and_start_no_item(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    Actions_ShowTray(TRUE);
    Key(VK_TAB, 0);
    Key(VK_TAB, 0);

    OnNextDialog(NoteTitleAndClose);
    Key(VK_RETURN, 0);
    CHECK(DialogCameUp());
    CHECK_STR(s_szDialog, L"Tray Icons");
    CHECK_STR(Focus(), L"actions");

    Key(VK_RIGHT, 0);
    OnNextDialog(NoteTitleAndClose);
    Key(VK_SPACE, 0);
    CHECK(DialogCameUp());
    CHECK_STR(s_szDialog, L"Notifications");

    Key(VK_DELETE, 0);
    Key(VK_RETURN, WITH_ALT);
    Key(VK_RIGHT, 0);
    Key(VK_RIGHT, 0);
    Key(VK_RETURN, 0);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
    CHECK_INT(g_outside.cLaunches, 0);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(g_outside.cProperties, 0);
}

static void Click(UINT idCommand)
{
    HWND hwndBar = GetDlgItem(g_hwndFrame, IDC_ACTIONS);
    RECT rc;
    LPARAM lPoint;

    CHECK(SendMessageW(hwndBar, TB_GETITEMRECT,
        (WPARAM)SendMessageW(hwndBar, TB_COMMANDTOINDEX, idCommand, 0), (LPARAM)&rc));
    lPoint = MAKELPARAM((rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2);
    PostMessageW(hwndBar, WM_LBUTTONDOWN, MK_LBUTTON, lPoint);
    PostMessageW(hwndBar, WM_LBUTTONUP, 0, lPoint);
    Pump();
}

static void the_mouse_presses_the_actions_too(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    Actions_ShowTray(TRUE);

    OnNextDialog(NoteTitleAndClose);
    Click(IDM_ACTION_TRAYICONS);
    CHECK(DialogCameUp());
    CHECK_STR(s_szDialog, L"Tray Icons");

    OnNextDialog(NoteTitleAndClose);
    Click(IDM_ACTION_NOTES);
    CHECK(DialogCameUp());
    CHECK_STR(s_szDialog, L"Notifications");

    Click(IDM_ACTION_HOME);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");

    /* The list waits for a click; Escape leaves it. */
    Click(IDM_ACTION_TASKS);
    CHECK(FindWindowW(L"PMShellSwitcher", NULL) != NULL);
    Switcher_Cancel();
}

/* Two marks, one here and one where the keyboard is, would leave a sighted user guessing. */
static void no_button_is_marked_once_the_keyboard_has_left(void)
{
    HWND hwndBar;

    Fixture_Reset();
    hwndBar = GetDlgItem(g_hwndFrame, IDC_ACTIONS);
    Actions_Focus();
    CHECK_INT(SendMessageW(hwndBar, TB_GETHOTITEM, 0, 0), 0);
    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"find box");
    CHECK_INT(SendMessageW(hwndBar, TB_GETHOTITEM, 0, 0), -1);
}

/* Beside Explorer the tray and the notifications are Explorer's. */
static void beside_explorer_there_is_only_the_house(void)
{
    HWND hwndBar;

    Fixture_Reset();
    hwndBar = GetDlgItem(g_hwndFrame, IDC_ACTIONS);
    CHECK_INT(SendMessageW(hwndBar, TB_BUTTONCOUNT, 0, 0), 1);
    CHECK_INT(SendMessageW(hwndBar, TB_COMMANDTOINDEX, IDM_ACTION_HOME, 0), 0);
    Key(VK_F4, WITH_CTRL);
    Key(VK_TAB, 0);
    Key(VK_TAB, 0);
    Key(VK_RIGHT, 0);
    CHECK_STR(Focus(), L"actions");
    Key(VK_SPACE, 0);
    CHECK_STR(Focus(), L"list of Main");
}

static WCHAR s_szOrder[256];

static void CALLBACK NoteOrder(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject,
    LONG idChild, DWORD idThread, DWORD dwTime)
{
    PMGROUP *pg = Workspace_GetActive();

    (void)hHook;
    (void)dwEvent;
    (void)idObject;
    (void)idThread;
    (void)dwTime;

    if (pg != NULL && hwnd == pg->hwnd)
        lstrcatW(s_szOrder, L"window ");
    else if (pg != NULL && hwnd == pg->hwndList)
        lstrcatW(s_szOrder, idChild == CHILDID_SELF ? L"list " : L"item ");
}

/*
 * Found by ear: Shift+Tab from the button to the list, and the item was read
 * twice. A list tells of the keyboard for itself and then for its item. NVDA
 * woke up at the first, and made the item of both. With the group's window
 * before them it wakes up at that, and finds the two together.
 */
static void the_group_window_has_the_keyboard_before_its_list(void)
{
    HWINEVENTHOOK hHook;

    Fixture_Reset();
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, NoteOrder,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);

    Key(VK_TAB, 0);
    Pump();
    s_szOrder[0] = L'\0';
    Key(VK_TAB, WITH_SHIFT);
    Pump();
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(s_szOrder, L"window list item ");

    /* As after a dialog, or another program. */
    SetFocus(NULL);
    SendMessageW(g_hwndFrame, WM_ACTIVATE, WA_INACTIVE, 0);
    Pump();
    s_szOrder[0] = L'\0';
    SetFocus(g_hwndFrame);
    Pump();
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(s_szOrder, L"window list item ");
    UnhookWinEvent(hHook);
}

/* ---- Tab ---- */

/* The frame is not a dialog, so Windows gives it no Tab key; PMShell does. */
static void tab_goes_from_the_list_to_the_button_to_the_find_box_and_back(void)
{
    Fixture_Reset();

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"groups button");

    Key(VK_TAB, 0);
    CHECK_STR(Focus(), L"actions");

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
    CHECK_STR(Focus(), L"actions");

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"groups button");

    Key(VK_TAB, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
}

static void tab_works_from_a_minimized_group_too(void)
{
    Fixture_Reset();
    Key(VK_F4, WITH_CTRL);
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

    CHECK_STR(AccessibleName(GetDlgItem(g_hwndFrame, IDM_WINDOW_GROUPS)), L"Manage groups, F6");
    GetWindowTextW(GetDlgItem(g_hwndFrame, IDM_WINDOW_GROUPS), szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Groups");
}

static int WidthOf(int id)
{
    RECT rc;

    GetWindowRect(GetDlgItem(g_hwndFrame, id), &rc);
    return rc.right - rc.left;
}

/* A word beside each picture; in a window too narrow for them the Find box comes first. */
static void the_buttons_have_a_word_while_there_is_room(void)
{
    RECT rc;
    int cxGroups, cxActions;

    Fixture_Reset();
    Actions_ShowTray(TRUE);
    GetWindowRect(g_hwndFrame, &rc);
    SetWindowPos(g_hwndFrame, NULL, 0, 0, 1100, 600, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Pump();
    cxGroups = WidthOf(IDM_WINDOW_GROUPS);
    cxActions = WidthOf(IDC_ACTIONS);
    CHECK_INT(WidthOf(IDC_FINDTEXT), 260);

    SetWindowPos(g_hwndFrame, NULL, 0, 0, 480, 600, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Pump();
    CHECK(WidthOf(IDM_WINDOW_GROUPS) < cxGroups);
    CHECK(WidthOf(IDC_ACTIONS) < cxActions * 2 / 3);
    CHECK(WidthOf(IDC_FINDTEXT) >= 120);

    SetWindowPos(g_hwndFrame, NULL, 0, 0, 1100, 600, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Pump();
    CHECK_INT(WidthOf(IDM_WINDOW_GROUPS), cxGroups);
    CHECK_INT(WidthOf(IDC_ACTIONS), cxActions);
    SetWindowPos(g_hwndFrame, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Pump();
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

    RUN(the_arrows_go_round_the_main_actions_and_each_is_heard);
    RUN(enter_and_space_press_the_action_and_start_no_item);
    RUN(the_mouse_presses_the_actions_too);
    RUN(no_button_is_marked_once_the_keyboard_has_left);
    RUN(beside_explorer_there_is_only_the_house);
    RUN(the_group_window_has_the_keyboard_before_its_list);
    RUN(tab_goes_from_the_list_to_the_button_to_the_find_box_and_back);
    RUN(shift_tab_goes_the_other_way_round);
    RUN(tab_works_from_a_minimized_group_too);
    RUN(the_button_says_what_it_does_and_which_key_does_the_same);
    RUN(the_buttons_have_a_word_while_there_is_room);
    RUN(enter_on_the_button_shows_the_groups_and_starts_no_item);
    RUN(space_on_the_button_shows_the_groups);
    RUN(item_commands_do_nothing_while_the_keyboard_is_on_the_button);
    RUN(a_command_that_needs_an_item_says_so_when_there_is_none);
    RUN(ctrl_r_shows_the_run_dialog);
    RUN(minimize_on_use_puts_pmshell_away_when_it_starts_a_program);
}
