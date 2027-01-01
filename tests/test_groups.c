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
#include "drag.h"
#include "group.h"
#include "settings.h"
#include "numberkeys.h"
#include "shortcut.h"
#include "sysint.h"
#include "workspace.h"

#include <sddl.h>

/* ---- Minimized groups ---- */

/*
 * Puts the keyboard on a minimized group whose place is known: Main is
 * minimized and stays current, and one step on is Accessories.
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
static void on_a_minimized_group_the_workspace_says_its_name(void)
{
    Fixture_Reset();
    GoToMinimizedAccessories();
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Accessories, minimized group");
}

/*
 * Reported by a user: Ctrl+F6 sometimes went to a list of programs and
 * sometimes to a row of names of groups.
 */
static void ctrl_f6_and_shift_f6_go_from_one_list_of_programs_to_the_next(void)
{
    Fixture_Reset();

    Key(VK_F6, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"list of Accessories");
    CHECK_STR(SelectedItem(), L"Character Map");

    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Empty");
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Games");

    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Empty");
    Key(VK_F6, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Accessories");
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Tools, Deep");
}

static void a_group_only_passed_through_is_put_away_again(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Empty"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);

    Key(VK_F6, WITH_CTRL);
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_NORMAL);
    Key(VK_F6, WITH_CTRL);
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_MINIMIZED);
    CHECK_STR(Focus(), L"list of Empty");

    /* One that was open stays so. */
    Key(VK_F6, WITH_CTRL);
    CHECK_INT(GroupWnd_GetState(Group(L"Empty")), GS_NORMAL);
    CHECK_INT(GroupWnd_GetState(Group(L"Main")), GS_NORMAL);
    CHECK_STR(Focus(), L"list of Games");

    /* Nor does reading the Start Menu again make it stay. */
    Key(VK_F5, 0);
    CHECK_STR(Focus(), L"list of Games");
    Workspace_SaveStates();
    CHECK_INT(Settings_GetGroupState(L"Games"), GS_MINIMIZED);
    CHECK_INT(Settings_GetGroupState(L"Empty"), GS_NORMAL);
    Workspace_OpenGroup(Group(L"Main"), -1);
    CHECK_INT(GroupWnd_GetState(Group(L"Games")), GS_MINIMIZED);
}

static void a_group_the_user_then_asks_for_stays_open(void)
{
    Fixture_Reset();
    Key(VK_F6, WITH_CTRL);
    Workspace_VisitGroup(Group(L"Accessories"));
    Key(VK_F6, WITH_CTRL);
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_NORMAL);
}

static void with_a_maximized_group_the_next_is_maximized_too(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndMDI, WM_MDIMAXIMIZE, (WPARAM)Group(L"Main")->hwnd, 0);
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Accessories");
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_MAXIMIZED);
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Empty");
    CHECK_INT(GroupWnd_GetState(Group(L"Accessories")), GS_MINIMIZED);
    Key(VK_F6, WITH_SHIFT);
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
    SendMessageW(g_hwndMDI, WM_MDIRESTORE, (WPARAM)Group(L"Main")->hwnd, 0);
}

/* The search results lie after the last group. */
static void the_search_results_are_on_the_round_too(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"a");
    Key(VK_DOWN, 0);
    CHECK_STR(Focus(), L"list of results");
    Key(VK_F6, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of results");
    Key(VK_F6, WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Tools, Deep");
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

/*
 * Reported by a user: Down Arrow past the last minimized group landed in the
 * items of one that was open. The arrows stay among the minimized ones.
 */
static void from_a_minimized_group_no_key_falls_into_an_open_one(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Tools, Deep"), -1);
    Workspace_OpenGroup(Group(L"Empty"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);
    Pump();
    StayOnIcon();

    /* Over the open one in between. */
    Key(VK_DOWN, 0);
    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Games");
    Key(VK_UP, 0);
    CHECK_STR(ActiveGroup(), L"Accessories");

    /* To the last minimized one, and no further. */
    Key(VK_END, 0);
    CHECK_STR(ActiveGroup(), L"Shared");
    Key(VK_DOWN, 0);
    CHECK_STR(ActiveGroup(), L"Shared");
    Type(L"t");
    CHECK_STR(ActiveGroup(), L"Shared");
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Shared, minimized group");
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

/* Asked for by a user, who knows it from Explorer. */
static void ctrl_w_does_what_ctrl_f4_does(void)
{
    Fixture_Reset();

    Key('W', WITH_CTRL);

    CHECK_INT(GroupWnd_GetState(Group(L"Main")), GS_MINIMIZED);
    CHECK_STR(AccessibleName(g_hwndMDI), L"Main, minimized group");

    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of Main");
    Key('W', WITH_CTRL | WITH_ALT);
    CHECK_INT(GroupWnd_GetState(Group(L"Main")), GS_NORMAL);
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

static int s_cMainHeard;

static void CALLBACK OnMainFocused(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject,
    LONG idChild, DWORD idThread, DWORD dwTime)
{
    (void)hHook; (void)dwEvent; (void)idObject; (void)idChild; (void)idThread; (void)dwTime;
    if (Group(L"Main") != NULL && hwnd == Group(L"Main")->hwndList)
        s_cMainHeard++;
}

/* The dialog closed, and a screen reader began with the group that was open before. */
static void after_f6_only_the_group_picked_gets_the_keyboard(void)
{
    HWINEVENTHOOK hHook;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), -1);
    Workspace_OpenGroup(Group(L"Main"), -1);
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, OnMainFocused,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    Pump();
    s_cMainHeard = 0;
    OnNextDialog(LookAtAllGroupsAndPickGames);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    Pump();
    CHECK_STR(Focus(), L"list of Games");
    CHECK_INT(s_cMainHeard, 0);
    UnhookWinEvent(hHook);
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
    Workspace_OpenGroup(Group(pszName), -1);
    StayOnIcon();
    CHECK_STR(ActiveGroup(), pszName);
    CHECK_STR(Focus(), L"workspace");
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

static WCHAR s_szItem[64];

static BOOL IsAt(const WCHAR *pszGroup, int x, int y, int cx, int cy)
{
    WINDOWPLACEMENT wp;

    wp.length = sizeof(wp);
    GetWindowPlacement(Group(pszGroup)->hwnd, &wp);
    return wp.rcNormalPosition.left == x && wp.rcNormalPosition.top == y &&
        wp.rcNormalPosition.right == x + cx && wp.rcNormalPosition.bottom == y + cy;
}

static void a_group_window_stays_where_the_user_put_it(void)
{
    RECT rc;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), 0);
    SetWindowPos(Group(L"Accessories")->hwnd, NULL, 37, 41, 300, 190, SWP_NOZORDER | SWP_NOACTIVATE);
    Key(VK_F5, 0);
    CHECK(IsAt(L"Accessories", 37, 41, 300, 190));

    /* Put away it keeps its place too, and so it does until the next start. */
    ShowWindow(Group(L"Accessories")->hwnd, SW_SHOWMINNOACTIVE);
    Key(VK_F5, 0);
    CHECK(IsAt(L"Accessories", 37, 41, 300, 190));
    Workspace_SaveWindows();
    CHECK(Settings_GetWindow(L"Accessories", &rc));
    CHECK(rc.left == 37 && rc.top == 41 && rc.right == 337 && rc.bottom == 231);

    CHECK(!Settings_GetWindow(L"No such group", &rc));
    WritePrivateProfileStringW(L"GroupWindows", L"Accessories", L"5 what", Fixture_Path(L"pmshell.ini"));
    CHECK(!Settings_GetWindow(L"Accessories", &rc));
}

/* Takes the chosen item by the mouse and lets it go in the middle of the other window, or of this part of it. */
static void (*s_pfnOnTheWay)(void);     /* what happens while the button is down */

static void DragTo(HWND hwndTo, const RECT *prcTo)
{
    PMGROUP *pg = Workspace_GetActive();
    NMLISTVIEW nm;
    RECT rc;
    POINT pt;

    ZeroMemory(&nm, sizeof(nm));
    nm.hdr.hwndFrom = pg->hwndList;
    nm.hdr.idFrom = (UINT_PTR)GetDlgCtrlID(pg->hwndList);
    nm.hdr.code = LVN_BEGINDRAG;
    nm.iItem = GroupWnd_GetSelection(pg);
    SendMessageW(pg->hwnd, WM_NOTIFY, nm.hdr.idFrom, (LPARAM)&nm);
    CHECK(Drag_IsOn());

    GetWindowRect(hwndTo, &rc);
    if (prcTo != NULL)
    {
        rc = *prcTo;
        MapWindowPoints(hwndTo, NULL, (POINT *)&rc, 2);
    }
    pt.x = (rc.left + rc.right) / 2;
    pt.y = (rc.top + rc.bottom) / 2;
    CHECK(WindowFromPoint(pt) != NULL);
    ScreenToClient(pg->hwnd, &pt);
    SendMessageW(pg->hwnd, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(pt.x, pt.y));
    if (s_pfnOnTheWay != NULL)
        s_pfnOnTheWay();
    SendMessageW(pg->hwnd, WM_LBUTTONUP, 0, MAKELPARAM(pt.x, pt.y));
    Pump();
    CHECK(!Drag_IsOn());
}

static void ChooseTheLast(void)
{
    GroupWnd_Select(Group(L"Main"), ListCount(Group(L"Main")) - 1);
}

static void the_mouse_drags_an_item_to_another_group(void)
{
    PMGROUP *pgTo;

    Fixture_Reset();
    pgTo = Group(L"Accessories");
    Workspace_OpenGroup(pgTo, 0);
    Workspace_OpenGroup(Group(L"Main"), -1);
    SetWindowPos(pgTo->hwnd, NULL, 330, 0, 200, 200, SWP_NOZORDER | SWP_NOACTIVATE);
    if (IsIconic(pgTo->hwnd))
        ShowWindow(pgTo->hwnd, SW_SHOWNOACTIVATE);
    SetWindowPos(Group(L"Main")->hwnd, NULL, 0, 0, 320, 200, SWP_NOZORDER | SWP_NOACTIVATE);
    GroupWnd_Select(Group(L"Main"), Model_FindItemByPath(Group(L"Main"), Fixture_Path(L"user\\Notepad.lnk")));
    CHECK_STR(SelectedItem(), L"Notepad");

    /* On its own window nothing happens. */
    DragTo(Group(L"Main")->hwnd, NULL);
    CHECK(Fixture_Exists(L"user\\Notepad.lnk"));

    DragTo(pgTo->hwnd, NULL);
    CHECK(!Fixture_Exists(L"user\\Notepad.lnk"));
    CHECK(Fixture_Exists(L"user\\Accessories\\Notepad.lnk"));
    CHECK_STR(ActiveGroup(), L"Main");

    /* A key or a refresh in the middle chooses another: what was taken is what goes. */
    CHECK_STR(ListItem(Group(L"Main"), 0), L"Calculator");
    GroupWnd_Select(Group(L"Main"), 0);
    s_pfnOnTheWay = ChooseTheLast;
    DragTo(pgTo->hwnd, NULL);
    s_pfnOnTheWay = NULL;
    CHECK(Fixture_Exists(L"user\\Paint.lnk"));
    CHECK(Fixture_Exists(L"user\\Accessories\\Calculator.lnk"));
}

/*
 * Windows itself shows a minimized window as a bar with "Acces..." on it, and
 * open ones lie over it. Ours are a row below, and do all that the bars did.
 */
static void the_minimized_groups_are_a_row_of_icons(void)
{
    HWND hwndList, hwndRow;
    RECT rc, rcRow, rcGroups, rcFrame;
    int iAt;

    Fixture_Reset();
    hwndList = GroupIcons();
    hwndRow = GetParent(hwndList);
    iAt = GroupIcon(L"Accessories");
    CHECK(iAt >= 0 && GroupIcon(L"Main") < 0);
    CHECK(!IsWindowVisible(Group(L"Accessories")->hwnd));
    CHECK_INT(SendMessageW(hwndList, LB_GETCURSEL, 0, 0), LB_ERR);

    /* No open group can lie over it. */
    GetWindowRect(hwndRow, &rcRow);
    GetWindowRect(g_hwndMDI, &rcGroups);
    CHECK(IsWindowVisible(hwndRow) && rcGroups.bottom == rcRow.top);

    /* What a finger finds there, and a click; the keyboard stays where it is for minimized groups. */
    SendMessageW(hwndList, LB_GETITEMRECT, (WPARAM)iAt, (LPARAM)&rc);
    CHECK(StrStrIW(AccessibleNameAt(hwndList, rc.left + 1, rc.bottom - 2), L"Accessories, minimized group, ") != NULL);
    SendMessageW(hwndList, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(rc.left + 5, rc.top + 5));
    SendMessageW(hwndList, WM_LBUTTONUP, 0, MAKELPARAM(rc.left + 5, rc.top + 5));
    Pump();
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"workspace");
    CHECK_INT(SendMessageW(hwndList, LB_GETCURSEL, 0, 0), iAt);

    /* An item dropped on it goes into the group. */
    Workspace_OpenGroup(Group(L"Main"), -1);
    Pump();
    GroupWnd_Select(Group(L"Main"), Model_FindItemByPath(Group(L"Main"), Fixture_Path(L"user\\Notepad.lnk")));
    DragTo(hwndList, &rc);
    CHECK(Fixture_Exists(L"user\\Accessories\\Notepad.lnk"));

    /* A double tap opens it. */
    CHECK(AccessibleAct(hwndList, GroupIcon(L"Accessories") + 1));
    Pump();
    CHECK_STR(Focus(), L"list of Accessories");
    CHECK(GroupIcon(L"Accessories") < 0);

    /* In a narrow window the buttons at the ends turn to the others, and move nobody. */
    GetWindowRect(g_hwndFrame, &rcFrame);
    SetWindowPos(g_hwndFrame, NULL, 0, 0, 300, rcFrame.bottom - rcFrame.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Pump();
    CHECK(IsWindowVisible(GetDlgItem(hwndRow, IDC_ICONSNEXT)));
    CHECK_INT(SendMessageW(hwndList, LB_GETTOPINDEX, 0, 0), 0);
    SendMessageW(GetDlgItem(hwndRow, IDC_ICONSNEXT), BM_CLICK, 0, 0);
    Pump();
    CHECK(SendMessageW(hwndList, LB_GETTOPINDEX, 0, 0) > 0);
    CHECK_STR(Focus(), L"list of Accessories");
    SetWindowPos(g_hwndFrame, NULL, 0, 0, rcFrame.right - rcFrame.left, rcFrame.bottom - rcFrame.top,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    /* A group that fills the window has all of it. */
    SendMessageW(g_hwndMDI, WM_MDIMAXIMIZE, (WPARAM)Group(L"Accessories")->hwnd, 0);
    Pump();
    CHECK(!IsWindowVisible(hwndRow));
    SendMessageW(g_hwndMDI, WM_MDIRESTORE, (WPARAM)Group(L"Accessories")->hwnd, 0);
    Pump();
    CHECK(IsWindowVisible(hwndRow));
}

static void an_empty_group_says_so_until_it_has_something(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Empty"), -1);
    /* And what to press; the words on the list are no item. */
    CHECK(StrStrW(AccessibleDescription(GetFocus()), L"This group is empty. Press Ctrl+N") != NULL);
    CHECK_INT(ListCount(Group(L"Empty")), 0);
    Fixture_MakeFile(L"user\\Empty\\One.lnk");
    Key(VK_F5, 0);
    CHECK_STR(SelectedItem(), L"One");
    CHECK_STR(AccessibleDescription(GetFocus()), L"");
}

/* Put away with a choice in it, and opened again after F5. */
static void f5_keeps_the_item_chosen_in_a_group_that_is_minimized(void)
{
    PMGROUP *pg;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), 1);
    pg = Group(L"Accessories");
    CHECK(pg->cItems > 1);
    lstrcpynW(s_szItem, SelectedItem(), ARRAYSIZE(s_szItem));
    ShowWindow(pg->hwnd, SW_SHOWMINNOACTIVE);
    Workspace_OpenGroup(Group(L"Main"), 0);
    Key(VK_F5, 0);
    Workspace_OpenGroup(Group(L"Accessories"), -1);
    CHECK_STR(SelectedItem(), s_szItem);
}

static void NameItPlay(HWND hwndDlg)
{
    WCHAR szText[64];

    GetWindowTextW(hwndDlg, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, L"Rename Program Group");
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

static void CallItPlay(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"Play");
    Dialog_Press(hwndDlg, IDOK);
}

/* Another program has the same name in another group: the key must not go to that one. */
static void a_number_key_goes_with_its_group(void)
{
    WCHAR szPath[MAX_PATH];

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Alpha"), NULL);
    CreateDirectoryW(Fixture_Path(L"user\\Zulu"), NULL);
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Alpha\\Open.lnk"), L"calc.exe"));
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Zulu\\Open.lnk"), L"notepad.exe"));
    Workspace_Reload(NULL, FALSE);
    NumberKeys_Set(1, Fixture_Path(L"user\\Zulu\\Open.lnk"));
    GoToMinimized(L"Zulu");
    OnNextDialog(CallItPlay);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK(NumberKeys_Get(1, szPath, ARRAYSIZE(szPath)));
    CHECK_STR(szPath, Fixture_Path(L"user\\Play\\Open.lnk"));
    NumberKeys_Set(1, NULL);
    Fixture_Reset();
}

/* Open, with an item chosen: ctrl+f2 is about the group all the same. */
static void ctrl_f2_renames_the_group_one_is_in(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), 2);
    CHECK_STR(SelectedItem(), L"Snipping Tool");
    ShowWindow(Group(L"Accessories")->hwnd, SW_MAXIMIZE);
    OnNextDialog(NameItPlay);
    Key(VK_F2, WITH_CTRL);

    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\Play\\Character Map.lnk"));
    CHECK_STR(ActiveGroup(), L"Play");
    CHECK_INT(GroupWnd_GetState(Group(L"Play")), GS_MAXIMIZED);
    CHECK_STR(Focus(), L"list of Play");
    CHECK_STR(SelectedItem(), L"Snipping Tool");
}

static void f2_on_a_minimized_group_renames_it(void)
{
    Fixture_Reset();
    GoToMinimized(L"Accessories");
    OnNextDialog(NameItPlay);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK_STR(AccessibleName(g_hwndMDI), L"Play, minimized group");
}

/* Everybody may do everything with the folder, but nobody may see what is in it. */
static BOOL HideContents(const WCHAR *pszFolder, BOOL fHide)
{
    PSECURITY_DESCRIPTOR psd = NULL;
    BOOL fDone = ConvertStringSecurityDescriptorToSecurityDescriptorW(
        fHide ? L"D:(D;;0x1;;;WD)(A;OICI;FA;;;WD)" : L"D:(A;OICI;FA;;;WD)", SDDL_REVISION_1, &psd, NULL) &&
        SetFileSecurityW(pszFolder, DACL_SECURITY_INFORMATION, psd);

    LocalFree(psd);
    return fDone;
}

/* It was taken for an empty one, and its folder deleted with all there may be in it. */
static void a_group_whose_folder_cannot_be_read_is_not_deleted(void)
{
    Fixture_Reset();
    GoToMinimized(L"Games");
    CHECK(HideContents(Fixture_Path(L"user\\Games"), TRUE));
    Key(VK_DELETE, WITH_SHIFT);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Games") != NULL);
    CHECK(HideContents(Fixture_Path(L"user\\Games"), FALSE));
    CHECK(Fixture_Exists(L"user\\Games\\Solitaire.lnk"));
}

static void shift_delete_on_a_minimized_group_deletes_it_for_good(void)
{
    Fixture_Reset();
    GoToMinimized(L"Games");
    g_outside.nAnswer = IDCANCEL;
    Key(VK_DELETE, WITH_SHIFT);
    CHECK(StrStrW(g_outside.szMessage, L"Games") != NULL);
    CHECK(StrStrIW(g_outside.szMessage, L"permanently") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"cannot be brought back") != NULL);
    CHECK_INT(g_outside.cFileOperations, 0);

    Key(VK_DELETE, WITH_SHIFT);
    CHECK_INT(g_outside.nOperation, FILEOP_DESTROY);
    CHECK(Group(L"Games") == NULL);

    Fixture_Reset();
    GoToMinimized(L"Accessories");
    Key(VK_DELETE, WITH_SHIFT);
    CHECK(StrStrW(g_outside.szMessage, L"shared") != NULL);
    CHECK(StrStrW(g_outside.szMessage, L"cannot be brought back") != NULL);
    CHECK_INT(g_outside.nOperation, FILEOP_DESTROY);
    CHECK(!Fixture_Exists(L"common\\Accessories"));
}

/* The File menu has the group one is in as well, open and with items or not. */
static void the_file_menu_deletes_the_group_one_is_in(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 1);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_DELETEGROUP, 0);
    CHECK_INT(g_outside.nOperation, FILEOP_DELETE);
    CHECK(!Fixture_Exists(L"user\\Games"));
    CHECK_STR(ActiveGroup(), L"Shared");
}

/* ---- The same from the list of all groups ---- */

static void SeePlayThenClose(HWND hwndDlg)
{
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_GROUPS));
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Play, open");
    CHECK(Dialog_HasEntry(hwndDlg, IDC_GROUPS, L"Main, current"));
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_GROUPS), 6);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void NameItPlayInTheList(HWND hwndDlg)
{
    OnNextDialog(SeePlayThenClose);
    NameItPlay(hwndDlg);
}

static void F2OnAccessories(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Accessories, open"));
    OnNextDialog(NameItPlayInTheList);
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_F2, 0);
}

static void f2_in_the_list_of_groups_renames_the_one_chosen(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), -1);
    Workspace_OpenGroup(Group(L"Main"), 2);
    OnNextDialog(F2OnAccessories);
    Key(VK_F6, 0);

    CHECK(DialogCameUp());
    CHECK(Fixture_Exists(L"user\\Play\\Character Map.lnk"));

    /* The user is where they were before F6. */
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"list of Main");
    CHECK_STR(SelectedItem(), L"Notepad");
}

static void SeeSharedThenOpenIt(HWND hwndDlg)
{
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_GROUPS));
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Shared, minimized");
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_GROUPS), 5);
    Dialog_Press(hwndDlg, IDOK);
}

static void DeleteGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    OnNextDialog(SeeSharedThenOpenIt);
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_DELETE, 0);
}

static void DestroyGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    OnNextDialog(SeeSharedThenOpenIt);
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_DELETE, WITH_SHIFT);
}

static void delete_in_the_list_of_groups_deletes_the_one_chosen(void)
{
    Fixture_Reset();
    OnNextDialog(DeleteGames);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.nOperation, FILEOP_DELETE);
    CHECK(!Fixture_Exists(L"user\\Games"));
    CHECK_STR(Focus(), L"list of Shared");

    Fixture_Reset();
    OnNextDialog(DestroyGames);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.nOperation, FILEOP_DESTROY);
}

static void DeleteMainWithTheButton(HWND hwndDlg)
{
    CHECK(IsWindowVisible(GetDlgItem(hwndDlg, IDC_RENAME)));
    Dialog_Press(hwndDlg, IDC_DELETE);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_GROUPS));
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Main, current");
    Dialog_Key(hwndDlg, IDC_GROUPS, VK_DOWN, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_GROUPS), L"Accessories, minimized");
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void the_list_of_groups_has_buttons_too_and_main_stays(void)
{
    Fixture_Reset();
    OnNextDialog(DeleteMainWithTheButton);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cFileOperations, 0);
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
        s_idFirstInMenu = GetMenuItemID((HMENU)SendMessageW(hwndMenu, 0x01E1 /* MN_GETHMENU */, 0, 0), 3);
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

static int s_cTold;

static void CALLBACK OnTold(HWINEVENTHOOK hHook, DWORD dwEvent, HWND hwnd, LONG idObject,
    LONG idChild, DWORD idThread, DWORD dwTime)
{
    (void)hHook;
    (void)dwEvent;
    (void)idThread;
    (void)dwTime;
    if (hwnd == g_hwndMDI && idObject == OBJID_CLIENT && idChild == CHILDID_SELF)
        s_cTold++;
}

/* The name of a minimized group on the way would be read before the list. */
static void on_the_way_to_the_next_group_no_minimized_one_is_named(void)
{
    HWINEVENTHOOK hHook;

    Fixture_Reset();
    hHook = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, NULL, OnTold,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    Pump();
    s_cTold = 0;
    Key(VK_F6, WITH_CTRL);
    Key(VK_F6, WITH_CTRL);
    Key(VK_F6, WITH_SHIFT);
    Pump();
    CHECK_INT(s_cTold, 0);
    UnhookWinEvent(hHook);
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
    hHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, NULL, OnTold,
        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    CHECK(hHook != NULL);

    s_cTold = 0;
    SetTimer(NULL, 0, 200, CloseMenu);
    SendMessageW(g_hwndMDI, WM_CONTEXTMENU, (WPARAM)g_hwndMDI, -1);
    Pump();
    CHECK_INT(s_cTold, 1);
    CHECK_STR(AccessibleName(g_hwndMDI), L"Games, minimized group");

    /* In an open group the list tells it by itself. */
    Key(VK_RETURN, 0);
    CHECK_STR(Focus(), L"list of Games");
    s_cTold = 0;
    SendMessageW(g_hwndFrame, WM_EXITMENULOOP, FALSE, 0);
    Pump();
    CHECK_INT(s_cTold, 0);

    UnhookWinEvent(hHook);
}

/* ---- Reading the Start Menu again ---- */

/* The user was on the first item of the other group. One that comes before it now does not take its place. */
static void the_first_item_of_a_group_stays_chosen_too(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    CHECK_STR(SelectedItem(), L"Minesweeper");
    Workspace_OpenGroup(Group(L"Main"), -1);
    CHECK(Fixture_MakeFile(L"user\\Games\\Aces.lnk"));
    Key(VK_F5, 0);
    Workspace_OpenGroup(Group(L"Games"), -1);
    CHECK_STR(SelectedItem(), L"Minesweeper");

    /* One that nobody has been in begins with the first. */
    Fixture_Reset();
    CHECK(Fixture_MakeFile(L"user\\Tools\\Deep\\Aces.lnk"));
    Key(VK_F5, 0);
    Workspace_OpenGroup(Group(L"Tools, Deep"), -1);
    CHECK_STR(SelectedItem(), L"Aces");
}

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

/* An installer may have been there since the Start Menu was read. */
static void a_group_that_has_got_a_group_in_it_since_is_not_deleted(void)
{
    Fixture_Reset();
    GoToMinimized(L"Games");
    CHECK(CreateDirectoryW(Fixture_Path(L"user\\Games\\New"), NULL));
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"Games, New") != NULL);
    CHECK_INT(g_outside.cFileOperations, 0);
}

static void NameTheGroupTools(HWND hwndDlg)
{
    Dialog_SetText(hwndDlg, IDC_NAME, L"Tools");
    Dialog_Press(hwndDlg, IDOK);
}

/* The folder is there, but as it only holds folders it is no group. */
static void the_name_of_a_folder_that_is_no_group_is_taken_too(void)
{
    Fixture_Reset();
    OnNextDialog(NameTheGroupTools);
    Key('N', WITH_CTRL | WITH_SHIFT);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Tools") != NULL);
}

static void PressOK(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDOK);
}

static void a_long_name_that_is_left_alone_stays(void)
{
    WCHAR szFolder[8 + 130];
    int i;

    Fixture_Reset();
    lstrcpyW(szFolder, L"user\\");
    for (i = 5; i < 5 + 130; i++)
        szFolder[i] = L'x';
    szFolder[i] = L'\0';
    CHECK(CreateDirectoryW(Fixture_Path(szFolder), NULL));
    Workspace_Reload(szFolder + 5, FALSE);

    OnNextDialog(PressOK);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cFileOperations, 0);
}

/* Shown, it ends in a space, which goes when the dialog closes. */
static void a_long_name_that_is_cut_at_a_space_stays_too(void)
{
    WCHAR szFolder[8 + 130];
    int i;

    Fixture_Reset();
    lstrcpyW(szFolder, L"user\\");
    for (i = 5; i < 5 + 128; i++)
        szFolder[i] = L'x';
    lstrcpyW(szFolder + i, L" y");
    CHECK(CreateDirectoryW(Fixture_Path(szFolder), NULL));
    Workspace_Reload(szFolder + 5, FALSE);

    OnNextDialog(PressOK);
    Key(VK_RETURN, WITH_ALT);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cFileOperations, 0);
}

static void f5_keeps_the_item_that_was_chosen(void)
{
    Fixture_Reset();
    GroupWnd_Select(Group(L"Main"), 3);
    CHECK_STR(SelectedItem(), L"Paint");
    CHECK(Fixture_MakeFile(L"user\\Abacus.lnk"));
    Key(VK_F5, 0);
    CHECK_INT(ListCount(Group(L"Main")), 5);
    CHECK_STR(SelectedItem(), L"Paint");
}

static void f5_after_a_search_stays_in_the_group_gone_to_since(void)
{
    Fixture_Reset();
    Key('F', WITH_CTRL);
    Type(L"note");
    Key(VK_DOWN, 0);
    CHECK_STR(Focus(), L"list of results");
    Workspace_VisitGroup(Group(L"Games"));
    Key(VK_F5, 0);
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK_STR(Focus(), L"list of Games");
}

void Tests_Groups(void)
{
    Test_Suite("Between the groups");

    RUN(on_a_minimized_group_the_workspace_says_its_name);
    RUN(ctrl_f6_and_shift_f6_go_from_one_list_of_programs_to_the_next);
    RUN(a_group_only_passed_through_is_put_away_again);
    RUN(a_group_the_user_then_asks_for_stays_open);
    RUN(with_a_maximized_group_the_next_is_maximized_too);
    RUN(the_search_results_are_on_the_round_too);
    RUN(on_the_way_to_the_next_group_no_minimized_one_is_named);
    RUN(ctrl_f6_comes_round_to_the_first_group_again);
    RUN(enter_on_a_minimized_group_opens_it_and_starts_nothing);
    RUN(on_a_minimized_group_the_arrows_go_to_the_groups_beside_it);
    RUN(on_a_minimized_group_a_letter_goes_to_the_next_group_that_starts_with_it);
    RUN(on_a_minimized_group_home_and_end_go_to_the_first_and_last_group);
    RUN(from_a_minimized_group_no_key_falls_into_an_open_one);
    RUN(ctrl_f4_minimizes_the_group_and_stays_on_it);
    RUN(ctrl_w_does_what_ctrl_f4_does);
    RUN(f6_lists_every_group_with_how_it_stands_and_opens_the_one_picked);
    RUN(after_f6_only_the_group_picked_gets_the_keyboard);
    RUN(escape_from_the_list_of_groups_changes_nothing);
    RUN(ctrl_shift_n_makes_a_new_group_and_opens_it);
    RUN(a_group_name_that_cannot_be_a_folder_is_refused);
    RUN(a_second_group_of_the_same_name_is_refused);
    RUN(delete_on_a_minimized_group_deletes_it_after_asking);
    RUN(a_group_all_users_share_is_deleted_only_after_saying_so);
    RUN(a_shared_group_that_cannot_be_deleted_stays_whole);
    RUN(main_and_startup_stay_and_so_does_a_group_with_groups_in_it);
    RUN(delete_in_an_empty_group_is_about_the_group);
    RUN(a_group_window_stays_where_the_user_put_it);
    RUN(the_mouse_drags_an_item_to_another_group);
    RUN(the_minimized_groups_are_a_row_of_icons);
    RUN(an_empty_group_says_so_until_it_has_something);
    RUN(f5_keeps_the_item_chosen_in_a_group_that_is_minimized);
    RUN(alt_enter_on_a_minimized_group_gives_it_another_name);
    RUN(a_group_inside_another_keeps_its_place_and_capitals_may_change);
    RUN(a_name_another_group_has_is_refused);
    RUN(a_group_that_windows_names_itself_is_not_renamed);
    RUN(a_number_key_goes_with_its_group);
    RUN(ctrl_f2_renames_the_group_one_is_in);
    RUN(f2_on_a_minimized_group_renames_it);
    RUN(shift_delete_on_a_minimized_group_deletes_it_for_good);
    RUN(a_group_whose_folder_cannot_be_read_is_not_deleted);
    RUN(the_file_menu_deletes_the_group_one_is_in);
    RUN(f2_in_the_list_of_groups_renames_the_one_chosen);
    RUN(delete_in_the_list_of_groups_deletes_the_one_chosen);
    RUN(the_list_of_groups_has_buttons_too_and_main_stays);
    RUN(the_applications_key_on_a_minimized_group_opens_its_menu);
    RUN(after_a_menu_a_screen_reader_is_told_where_the_keyboard_is);
    RUN(f5_picks_up_what_changed_on_disk_and_keeps_the_user_where_they_were);
    RUN(the_first_item_of_a_group_stays_chosen_too);
    RUN(f5_leaves_every_group_as_it_stood);
    RUN(a_group_that_has_got_a_group_in_it_since_is_not_deleted);
    RUN(the_name_of_a_folder_that_is_no_group_is_taken_too);
    RUN(a_long_name_that_is_left_alone_stays);
    RUN(a_long_name_that_is_cut_at_a_space_stays_too);
    RUN(f5_keeps_the_item_that_was_chosen);
    RUN(f5_after_a_search_stays_in_the_group_gone_to_since);
}
