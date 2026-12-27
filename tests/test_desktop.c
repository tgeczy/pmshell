/*
 * TEST_DESKTOP.C
 *   The Desktop as a window of its own, the ways to it, and the keys that
 *   go between open windows. The folders are the tests' own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "actions.h"
#include "desktop.h"
#include "group.h"
#include "grouporder.h"
#include "hotkeys.h"
#include "settings.h"
#include "workspace.h"

static const WCHAR *const c_apszFiles[] = {
    L"desktop\\Browser.lnk", L"desktop\\Report.doc", L"desktop\\Report.pdf", L"desktop\\setup.exe",
    L"desktop\\Old Stuff\\inside.txt", L"desktop-common\\Reader.lnk", L"desktop\\secret.txt", L"desktop\\desktop.ini"
};

static void RemoveDesktop(void)
{
    static const WCHAR *const c_apszMore[] = {
        L"desktop\\Download.zip", L"desktop\\Letter.doc", L"desktop\\Calculator.lnk", L"user\\Report.doc"
    };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszFiles); i++)
    {
        SetFileAttributesW(Fixture_Path(c_apszFiles[i]), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(Fixture_Path(c_apszFiles[i]));
    }
    for (i = 0; i < ARRAYSIZE(c_apszMore); i++)
        DeleteFileW(Fixture_Path(c_apszMore[i]));

    RemoveDirectoryW(Fixture_Path(L"desktop\\Old Stuff"));
    RemoveDirectoryW(Fixture_Path(L"desktop"));
    RemoveDirectoryW(Fixture_Path(L"desktop-common"));
}

static void Begin(void)
{
    UINT i;

    RemoveDesktop();
    SHCreateDirectoryExW(NULL, Fixture_Path(L"desktop\\Old Stuff"), NULL);
    SHCreateDirectoryExW(NULL, Fixture_Path(L"desktop-common"), NULL);
    for (i = 0; i < ARRAYSIZE(c_apszFiles); i++)
        CHECK(Fixture_MakeFile(c_apszFiles[i]));
    SetFileAttributesW(Fixture_Path(L"desktop\\secret.txt"), FILE_ATTRIBUTE_HIDDEN);

    Fixture_Reset();
    CHECK(Group(L"Desktop") != NULL);
}

static void End(void)
{
    RemoveDesktop();
    Fixture_Reset();
    CHECK(Group(L"Desktop") == NULL);
}

static const WCHAR *Names(void)
{
    static WCHAR s_szNames[512];
    const PMGROUP *pg = Group(L"Desktop");
    UINT i;

    s_szNames[0] = L'\0';
    for (i = 0; pg != NULL && i < pg->cItems; i++)
    {
        if (i > 0)
            lstrcatW(s_szNames, L"|");
        lstrcatW(s_szNames, pg->pItems[i].pszName);
    }
    return s_szNames;
}

static void Choose(const WCHAR *pszName)
{
    PMGROUP *pg = Group(L"Desktop");
    UINT i;

    for (i = 0; i < pg->cItems; i++)
    {
        if (lstrcmpW(pg->pItems[i].pszName, pszName) == 0)
        {
            Workspace_OpenGroup(pg, (int)i);
            return;
        }
    }
    CHECK_STR(L"not on the Desktop", pszName);
}

static void it_has_everything_that_is_not_hidden(void)
{
    Begin();
    CHECK_STR(Names(), L"Browser|Old Stuff|Reader|Report.doc|Report.pdf|setup.exe");

    /* A folder on the Desktop is an item; it makes no group. */
    CHECK(Group(L"Old Stuff") == NULL);
    CHECK(Group(L"Desktop, Old Stuff") == NULL);
    End();
}

/* The Recycle Bin and the user's own folder are no files on the desktop, but belong there. */
static void the_places_of_windows_come_first_and_open(void)
{
    Begin();
    g_outside.fPlaces = TRUE;
    Key(VK_F5, 0);
    CHECK_STR(Names(), L"Zoe|Recycle Bin|Browser|Old Stuff|Reader|Report.doc|Report.pdf|setup.exe");

    Choose(L"Recycle Bin");
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szLaunched, L"::{645FF040-5081-101B-9F08-00AA002F954E}");
    Choose(L"Zoe");
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"desktop\\Old Stuff"));
    CHECK_INT(g_outside.cLaunches, 2);
    End();
}

/* The user's folder is everything they have. */
static void the_places_of_windows_cannot_be_deleted_moved_or_renamed(void)
{
    static const WCHAR *const apszPlaces[] = { L"Zoe", L"Recycle Bin" };
    static const struct { UINT vk; int nWith; } aKeys[] = {
        { VK_DELETE, 0 }, { VK_DELETE, WITH_SHIFT }, { VK_F2, 0 }, { VK_F7, 0 }, { VK_F8, 0 }
    };
    UINT i, j;

    Begin();
    g_outside.fPlaces = TRUE;
    Key(VK_F5, 0);
    g_outside.nAnswer = IDOK;

    for (i = 0; i < ARRAYSIZE(apszPlaces); i++)
    {
        for (j = 0; j < ARRAYSIZE(aKeys); j++)
        {
            g_outside.szMessage[0] = L'\0';
            Choose(apszPlaces[i]);
            Key(aKeys[j].vk, aKeys[j].nWith);
            CHECK(StrStrW(g_outside.szMessage, L"part of Windows") != NULL);
        }
    }

    /* Found with the Find box they are just as safe. */
    g_outside.szMessage[0] = L'\0';
    Key('F', WITH_CTRL);
    Type(L"zoe");
    Key(VK_RETURN, 0);
    Key(VK_DELETE, 0);
    CHECK(StrStrW(g_outside.szMessage, L"part of Windows") != NULL);

    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_INT(g_outside.cStrayDialogs, 0);
    CHECK(Fixture_Exists(L"desktop\\Old Stuff\\inside.txt"));
    End();
}

static void enter_opens_documents_programs_and_folders(void)
{
    Begin();
    Choose(L"Report.doc");
    Key(VK_RETURN, 0);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"Report.doc");
    Choose(L"Old Stuff");
    Key(VK_RETURN, 0);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"Old Stuff");
    CHECK_INT(g_outside.cLaunches, 2);
    End();
}

static void it_is_not_renamed_or_deleted_itself(void)
{
    Begin();
    Workspace_OpenGroup(Group(L"Desktop"), 0);
    Key(VK_F2, WITH_CTRL);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Desktop") != NULL);

    /* Put away, Delete is for the group. */
    StayOnIcon();
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 2);
    CHECK(Fixture_Exists(L"desktop\\Report.doc"));
    End();
}

/* A saved file must not pull the user out of what they are doing. */
static void what_lands_there_is_found_and_disturbs_nobody(void)
{
    Begin();
    Workspace_OpenGroup(Group(L"Games"), 1);
    CHECK(Fixture_MakeFile(L"desktop\\Download.zip"));
    SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, TRUE, 0);
    CHECK(StrStrW(Names(), L"Download.zip") != NULL);
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK_STR(Focus(), L"list of Games");
    CHECK_INT(GroupWnd_GetSelection(Group(L"Games")), 1);

    /* On the Desktop itself one stays on the same thing, though its place has moved. */
    Choose(L"Report.pdf");
    CHECK(Fixture_MakeFile(L"desktop\\Letter.doc"));
    SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, TRUE, 0);
    CHECK_STR(Focus(), L"list of Desktop");
    CHECK_STR(Group(L"Desktop")->pItems[GroupWnd_GetSelection(Group(L"Desktop"))].pszName, L"Report.pdf");
    CHECK_INT(ListCount(Group(L"Desktop")), 8);
    End();
}

static void PressD(void)
{
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_DESKTOP, 0);
    Pump();
}

static void windows_d_goes_there_and_back(void)
{
    HWND hwndOther;

    Begin();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_DESKTOP], MOD_WIN | MOD_NOREPEAT);

    hwndOther = CreateWindowW(L"STATIC", L"Other", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    SetActiveWindow(g_hwndFrame);
    g_outside.hwndFront = hwndOther;
    g_outside.fBehind = TRUE;
    PressD();
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    CHECK_STR(ActiveGroup(), L"Desktop");
    CHECK_STR(Focus(), L"list of Desktop");

    g_outside.hwndFront = g_hwndFrame;
    g_outside.fBehind = FALSE;
    PressD();
    CHECK(g_outside.hwndSwitchedTo == hwndOther);
    CHECK_INT(g_outside.cSwitches, 2);

    /* With nowhere to go back to, one stays. */
    PressD();
    CHECK_STR(Focus(), L"list of Desktop");
    CHECK_INT(g_outside.cSwitches, 2);
    DestroyWindow(hwndOther);
    HotKeys_Take(FALSE);
    End();
}

/* Minimized, or behind a menu or a list of its own, PMShell is not where the user is. */
static void windows_d_brings_a_minimized_pmshell_up(void)
{
    Begin();
    Workspace_OpenGroup(Group(L"Desktop"), 0);
    ShowWindow(g_hwndFrame, SW_SHOWMINNOACTIVE);
    g_outside.hwndFront = g_hwndFrame;
    PressD();
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    ShowWindow(g_hwndFrame, SW_RESTORE);
    Pump();

    g_outside.hwndSwitchedTo = NULL;
    g_outside.hwndFront = GetDlgItem(g_hwndFrame, IDC_ACTIONS);
    PressD();
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    CHECK_STR(ActiveGroup(), L"Desktop");
    End();
}

static void it_has_a_button_and_only_if_it_is_there(void)
{
    HWND hwndBar = GetDlgItem(g_hwndFrame, IDC_ACTIONS);

    Begin();
    CHECK(SendMessageW(hwndBar, TB_COMMANDTOINDEX, IDM_ACTION_DESKTOP, 0) >= 0);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_ACTION_DESKTOP, 0);
    CHECK_STR(Focus(), L"list of Desktop");
    End();
    CHECK_INT(SendMessageW(hwndBar, TB_COMMANDTOINDEX, IDM_ACTION_DESKTOP, 0), -1);
}

static void Answer(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDOK);
}

/* Main is the first in the list of places. */
static void a_document_can_go_from_there_to_a_group(void)
{
    Begin();
    Choose(L"Report.doc");
    OnNextDialog(Answer);
    Key(VK_F8, 0);
    CHECK(DialogCameUp());
    CHECK_STR(PathFindFileNameW(g_outside.szFile), L"Report.doc");
    CHECK_STR(g_outside.szToFolder, Fixture_Path(L"user"));
    CHECK_INT(g_outside.cMessages, 0);
    End();
}

static WCHAR s_szName[64];

static void LookAtName(HWND hwndDlg)
{
    GetDlgItemTextW(hwndDlg, IDC_NAME, s_szName, ARRAYSIZE(s_szName));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_new_name_leaves_the_end_of_the_file_name_alone(void)
{
    Begin();
    Choose(L"Report.pdf");
    OnNextDialog(LookAtName);
    Key(VK_F2, 0);
    CHECK(DialogCameUp());
    CHECK_STR(s_szName, L"Report");
    End();
}

/* ---- Between open windows ---- */

static void ctrl_tab_goes_between_open_windows_only(void)
{
    Begin();
    Workspace_OpenGroup(Group(L"Games"), 0);
    Workspace_OpenGroup(Group(L"Desktop"), 0);
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Games");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Desktop");
    Key(VK_TAB, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
    CHECK(!IsIconic(Group(L"Games")->hwnd));
    CHECK(IsIconic(Group(L"Accessories")->hwnd));
    End();
}

/* Reported by a user: from the Desktop one wants back to where one was, not to the next name. */
static void ctrl_tab_goes_first_to_the_window_used_last(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Accessories"), 0);
    Workspace_OpenGroup(Group(L"Games"), 0);
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Accessories");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Games");
    Key(VK_TAB, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(Focus(), L"list of Main");
}

/* Reported by a user: it went to the names of the groups, though others were open. */
static void ctrl_f4_goes_back_to_the_window_used_before(void)
{
    Begin();
    Workspace_OpenGroup(Group(L"Games"), 0);
    Workspace_OpenGroup(Group(L"Main"), 0);
    Workspace_VisitGroup(Group(L"Desktop"));
    Key(VK_F4, WITH_CTRL);
    CHECK(IsIconic(Group(L"Desktop")->hwnd));
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_F4, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Games");

    /* The last one closed, its name stays under the keys. */
    Key(VK_F4, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Games");
    CHECK(IsIconic(Group(L"Games")->hwnd));
    CHECK(GetFocus() == g_hwndMDI);
    CHECK_STR(AccessibleName(g_hwndMDI), L"Games, minimized group");
    CHECK_STR(AccessibleDescription(g_hwndMDI), L"Workspace");
    Key(VK_RETURN, 0);
    CHECK_STR(AccessibleName(g_hwndMDI), L"Workspace");
    CHECK_STR(AccessibleDescription(g_hwndMDI), L"");
    End();
}

/* The list of groups is what is there beside the one window; a user was told that there was nothing. */
static void ctrl_tab_from_the_only_window_goes_to_the_names_of_the_groups(void)
{
    Fixture_Reset();
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Accessories");
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(AccessibleName(g_hwndMDI), L"Accessories, minimized group");
    CHECK(!IsIconic(Group(L"Main")->hwnd));
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Main");
    Key(VK_TAB, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(ActiveGroup(), L"Tools, Deep");
    CHECK_STR(Focus(), L"workspace");
}

/* Reported by a user: it went to the group after the one that was open. */
static void ctrl_tab_comes_to_the_names_at_the_first(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    ShowWindow(Group(L"Main")->hwnd, SW_SHOWMINNOACTIVE);
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"workspace");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Games");
}

static void ctrl_tab_with_none_open_goes_round_the_names(void)
{
    Fixture_Reset();
    Key(VK_F4, WITH_CTRL);
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Accessories");
    Key(VK_TAB, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(ActiveGroup(), L"Main");
    Key(VK_TAB, WITH_CTRL | WITH_SHIFT);
    CHECK_STR(ActiveGroup(), L"Tools, Deep");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(Focus(), L"workspace");
    CHECK_STR(FindBoxStatus(), L"");
}

/* F3 can keep all names out of the workspace. The key is not dead then either. */
static void ctrl_tab_with_no_names_shown_goes_to_the_next_group(void)
{
    Fixture_Reset();
    g_settings.nMenuGroups = 0;
    Workspace_Reload(NULL, FALSE);
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Accessories");
}

static void groups_can_take_each_others_place_instead(void)
{
    Fixture_Reset();
    g_settings.nGroupOrder = GROUPS_BYNAME;
    g_settings.fOwnWindows = FALSE;
    Workspace_VisitGroup(Group(L"Games"));
    CHECK(IsIconic(Group(L"Main")->hwnd));
    CHECK_STR(Focus(), L"list of Games");
    Key(VK_TAB, WITH_CTRL);
    CHECK_STR(Focus(), L"list of Shared");
    CHECK(IsIconic(Group(L"Games")->hwnd));

    Fixture_Reset();
    Workspace_VisitGroup(Group(L"Games"));
    CHECK(!IsIconic(Group(L"Main")->hwnd));
}

void Tests_Desktop(void)
{
    Test_Suite("The Desktop, and open windows");

    RUN(it_has_everything_that_is_not_hidden);
    RUN(the_places_of_windows_come_first_and_open);
    RUN(the_places_of_windows_cannot_be_deleted_moved_or_renamed);
    RUN(enter_opens_documents_programs_and_folders);
    RUN(it_is_not_renamed_or_deleted_itself);
    RUN(what_lands_there_is_found_and_disturbs_nobody);
    RUN(windows_d_goes_there_and_back);
    RUN(windows_d_brings_a_minimized_pmshell_up);
    RUN(it_has_a_button_and_only_if_it_is_there);
    RUN(a_document_can_go_from_there_to_a_group);
    RUN(a_new_name_leaves_the_end_of_the_file_name_alone);
    RUN(ctrl_tab_goes_between_open_windows_only);
    RUN(ctrl_tab_goes_first_to_the_window_used_last);
    RUN(ctrl_f4_goes_back_to_the_window_used_before);
    RUN(ctrl_tab_from_the_only_window_goes_to_the_names_of_the_groups);
    RUN(ctrl_tab_comes_to_the_names_at_the_first);
    RUN(ctrl_tab_with_none_open_goes_round_the_names);
    RUN(ctrl_tab_with_no_names_shown_goes_to_the_next_group);
    RUN(groups_can_take_each_others_place_instead);
}
