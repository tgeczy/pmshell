/*
 * TEST_FOLLOW.C
 *   Groups follow the disk without F5, and the user is not disturbed.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "diskwatch.h"
#include "workspace.h"

/* As an installation does it: a folder, and a shortcut in it. */
static BOOL MakeGroup(const WCHAR *pszFolder, const WCHAR *pszFile)
{
    CreateDirectoryW(Fixture_Path(pszFolder), NULL);
    return Fixture_MakeFile(pszFile);
}

static void DiskChanged(void)
{
    SendMessageW(g_hwndFrame, WM_DISKCHANGED, 0, 0);
    Pump();
}

static void a_new_shortcut_comes_by_itself_and_the_user_stays_where_they_are(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Main"), 2);
    CHECK_STR(SelectedItem(), L"Notepad");

    CHECK(Fixture_MakeFile(L"user\\AAA.lnk"));
    DiskChanged();
    CHECK(Model_FindItemByPath(Group(L"Main"), Fixture_Path(L"user\\AAA.lnk")) >= 0);
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(SelectedItem(), L"Notepad");
    CHECK_STR(Focus(), L"list of Main");
}

static void nothing_is_touched_when_nothing_has_changed(void)
{
    HWND hwndList;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Main"), 2);
    hwndList = Group(L"Main")->hwndList;
    CHECK(ListView_GetItemCount(hwndList) > 2);
    ListView_SetItemState(hwndList, 1, LVIS_CUT, LVIS_CUT);     /* a mark that a list filled anew would not have */
    DiskChanged();
    CHECK(Group(L"Main")->hwndList == hwndList);
    CHECK(ListView_GetItemState(hwndList, 1, LVIS_CUT) != 0);
}

static void a_new_group_waits_until_the_user_has_gone(void)
{
    HWND hwndMain;

    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Main"), 2);
    hwndMain = Group(L"Main")->hwnd;
    CHECK(MakeGroup(L"user\\Fresh", L"user\\Fresh\\New.lnk"));

    DiskChanged();
    CHECK(Group(L"Fresh") == NULL);
    CHECK(Group(L"Main")->hwnd == hwndMain);
    CHECK_STR(SelectedItem(), L"Notepad");

    SetFocus(NULL);
    SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, FALSE, 0);
    Pump();
    CHECK(Group(L"Fresh") != NULL);
    CHECK(GetFocus() == NULL);

    /* And back: as it was. */
    SetFocus(g_hwndFrame);
    Pump();
    CHECK_STR(ActiveGroup(), L"Main");
    CHECK_STR(SelectedItem(), L"Notepad");
    CHECK_STR(Focus(), L"list of Main");
}

static int s_cGroupsInDialog;

static void ChangeUnderTheDialog(HWND hwndDlg)
{
    MakeGroup(L"user\\Second", L"user\\Second\\New.lnk");
    SendMessageW(g_hwndFrame, WM_DISKCHANGED, 0, 0);
    s_cGroupsInDialog = Group(L"Second") != NULL;
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void nothing_changes_under_an_open_dialog(void)
{
    Fixture_Reset();
    OnNextDialog(ChangeUnderTheDialog);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    CHECK_INT(s_cGroupsInDialog, 0);

    SetFocus(NULL);
    DiskChanged();
    CHECK(Group(L"Second") != NULL);
    SetFocus(g_hwndFrame);
    Pump();
}

static int CountOfMessages(DWORD msWait)
{
    DWORD dwStart = GetTickCount();
    int c = 0;
    MSG msg;

    while (GetTickCount() - dwStart < msWait)
    {
        while (PeekMessageW(&msg, g_hwndFrame, WM_DISKCHANGED, WM_DISKCHANGED, PM_REMOVE))
            c++;
        Sleep(20);
    }
    return c;
}

/* The real one, on the folders of the tests. */
static void many_files_are_told_of_once(void)
{
    WCHAR szUser[MAX_PATH];
    const WCHAR *apsz[2];

    Fixture_Reset();
    lstrcpynW(szUser, Fixture_Path(L"user"), MAX_PATH);
    apsz[0] = szUser;
    apsz[1] = L"";
    CHECK(DiskWatch_Start(apsz, 2, 1));
    Sleep(200);
    MakeGroup(L"user\\Watched", L"user\\Watched\\1.lnk");
    Fixture_MakeFile(L"user\\Watched\\2.lnk");
    Sleep(300);
    Fixture_MakeFile(L"user\\Watched\\3.lnk");
    CHECK_INT(CountOfMessages(1900), 1);
    CHECK_INT(CountOfMessages(1300), 0);
    DiskWatch_Stop();
}

void Tests_Follow(void)
{
    Test_Suite("Groups follow the disk");

    RUN(a_new_shortcut_comes_by_itself_and_the_user_stays_where_they_are);
    RUN(nothing_is_touched_when_nothing_has_changed);
    RUN(a_new_group_waits_until_the_user_has_gone);
    RUN(nothing_changes_under_an_open_dialog);
    RUN(many_files_are_told_of_once);
}
