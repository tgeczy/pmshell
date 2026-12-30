/*
 * TEST_APPS.C
 *   The "Windows Apps" group. The apps here are made up; none is started.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "apphost.h"
#include "appwatch.h"
#include "group.h"
#include "resource.h"
#include "settings.h"
#include "workspace.h"

static const WCHAR c_szTerminal[] = L"shell:AppsFolder\\Test.Terminal_0123456789abc!App";

static BOOL s_fShown, s_fTicked;

/* The group as it is once the user has asked for it, and its first item chosen. */
static void Begin(void)
{
    Fixture_Reset();
    g_outside.fHasApps = TRUE;
    g_settings.fApps = TRUE;
    Workspace_Reload(NULL, FALSE);
    CHECK(Group(L"Windows Apps") != NULL);
    if (Group(L"Windows Apps") != NULL)
        Workspace_OpenGroup(Group(L"Windows Apps"), 0);
}

static void End(void)
{
    g_settings.fApps = FALSE;
    Workspace_Reload(NULL, FALSE);
    CHECK(Group(L"Windows Apps") == NULL);
}

static void Look(HWND hwndDlg)
{
    HWND hwndBox = GetDlgItem(hwndDlg, IDC_APPS);

    Dialog_ChooseTab(hwndDlg, IDC_SETTINGSTABS, 1);     /* Groups */
    s_fShown = IsWindowEnabled(hwndBox) && (GetWindowLongW(hwndBox, GWL_STYLE) & WS_VISIBLE);
    s_fTicked = IsDlgButtonChecked(hwndDlg, IDC_APPS) == BST_CHECKED;
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void Tick(HWND hwndDlg)
{
    CheckDlgButton(hwndDlg, IDC_APPS, BST_CHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

static void PressF3(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
}

static void there_is_no_such_group_until_the_user_wants_it(void)
{
    Fixture_Reset();
    g_outside.fHasApps = TRUE;
    Key(VK_F5, 0);
    CHECK(Group(L"Windows Apps") == NULL);

    PressF3(Look);
    CHECK(s_fShown);
    CHECK(!s_fTicked);

    PressF3(Tick);
    CHECK(Group(L"Windows Apps") != NULL);

    /* Whoever ticked the box looked for it among the first groups, where it is not. It opens; but only this once. */
    CHECK_STR(Focus(), L"list of Windows Apps");
    CHECK_INT(GetPrivateProfileIntW(L"Settings", L"WindowsApps", 0, Fixture_Path(L"pmshell.ini")), 1);
    PressF3(Look);
    CHECK(s_fTicked);

    Workspace_OpenGroup(Group(L"Main"), 0);
    PressF3(Tick);
    CHECK_STR(Focus(), L"list of Main");
    End();
}

static void it_is_only_offered_where_apps_can_run(void)
{
    /* Windows 7. */
    Fixture_Reset();
    PressF3(Look);
    CHECK(!s_fShown);

    /* In place of Explorer, before 24H2: they are there, but nothing gives them a window. */
    g_outside.fHasApps = TRUE;
    g_outside.fIsShell = TRUE;
    PressF3(Look);
    CHECK(!s_fShown);
    g_settings.fApps = TRUE;
    Workspace_Reload(NULL, FALSE);
    CHECK(Group(L"Windows Apps") == NULL);

    g_outside.fHasAppHost = TRUE;
    PressF3(Look);
    CHECK(s_fShown);
    Workspace_Reload(NULL, FALSE);
    CHECK(Group(L"Windows Apps") != NULL);
    g_outside.fIsShell = FALSE;
    End();
}

static void enter_opens_the_app(void)
{
    Begin();
    CHECK_STR(Focus(), L"list of Windows Apps");
    CHECK_STR(SelectedItem(), L"Paint 3D");
    Key(VK_DOWN, 0);
    Key(VK_RIGHT, 0);
    CHECK_STR(SelectedItem(), L"Terminal");
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szApp, c_szTerminal);
    CHECK_INT(g_outside.cLaunches, 0);
    End();
}

static void what_needs_a_file_says_that_there_is_none(void)
{
    static const struct { UINT vkKey, fModifiers; } c_aKeys[] = {
        { VK_F7, 0 }, { VK_F8, 0 }, { VK_DELETE, 0 }, { VK_DELETE, WITH_SHIFT }, { VK_F2, 0 }, { VK_F2, WITH_CTRL }, { VK_RETURN, WITH_ALT }, { 'N', WITH_CTRL }
    };
    UINT i;

    Begin();
    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        Key(c_aKeys[i].vkKey, c_aKeys[i].fModifiers);
        CHECK_INT(g_outside.cMessages, (int)i + 1);
        CHECK(StrStrW(g_outside.szMessage, L"Windows Apps") != NULL);
        CHECK(!DialogCameUp());
    }
    CHECK_INT(g_outside.cFileOperations, 0);
    CHECK_INT(g_outside.cProperties, 0);

    /* The group itself. */
    StayOnIcon();
    Key(VK_DELETE, 0);
    Key(VK_RETURN, WITH_ALT);
    CHECK_INT(g_outside.cMessages, (int)ARRAYSIZE(c_aKeys) + 2);
    CHECK_INT(g_outside.cFileOperations, 0);
    End();
}

static BOOL s_fOffered;

static void LookForTheGroup(HWND hwndDlg)
{
    int i;

    s_fOffered = FALSE;
    for (i = 0; i < Dialog_EntryCount(hwndDlg, IDC_GROUPS); i++)
        s_fOffered |= StrStrW(Dialog_GetEntry(hwndDlg, IDC_GROUPS, i), L"Windows Apps") != NULL;
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void it_is_on_f6_but_no_item_can_go_there(void)
{
    Begin();
    OnNextDialog(LookForTheGroup);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    CHECK(s_fOffered);

    Workspace_OpenGroup(Group(L"Main"), 0);
    OnNextDialog(LookForTheGroup);
    Key(VK_F7, 0);
    CHECK(DialogCameUp());
    CHECK(!s_fOffered);
    End();
}

static void f5_reads_the_apps_again_and_keeps_your_place(void)
{
    Begin();
    GroupWnd_Select(Group(L"Windows Apps"), 1);
    Key(VK_F5, 0);
    CHECK_STR(ActiveGroup(), L"Windows Apps");
    CHECK_STR(SelectedItem(), L"Terminal");
    End();
}

static void the_search_finds_apps_too(void)
{
    Begin();
    Key('F', WITH_CTRL);
    Type(L"termin");
    Key(VK_DOWN, 0);
    CHECK_STR(Focus(), L"list of results");
    CHECK_STR(SelectedItem(), L"Terminal, Windows Apps");
    Key(VK_DELETE, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cFileOperations, 0);
    Key(VK_RETURN, 0);
    CHECK_STR(g_outside.szApp, c_szTerminal);
    End();
}

static void an_app_that_does_not_open_is_told(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_APPFAILED, ERROR_TIMEOUT, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"1460") != NULL);
}

/* A song played, and PMShell said that the app had not opened: Windows had said so of one that was on its way. */
static void an_app_that_is_there_is_not_told_as_missing(void)
{
    CHECK(!AppHost_MustTell(FALSE, 0, FALSE));
    CHECK(!AppHost_MustTell(FALSE, ERROR_TIMEOUT, TRUE));
    CHECK(AppHost_MustTell(FALSE, ERROR_TIMEOUT, FALSE));

    /* An app that has come counts for more than any word of Windows. */
    CHECK(!AppHost_MustTell(FALSE, ERROR_FILE_NOT_FOUND, TRUE));
    CHECK(AppHost_MustTell(FALSE, ERROR_FILE_NOT_FOUND, FALSE));
    CHECK(AppHost_MustTell(FALSE, ERROR_NO_ASSOCIATION, FALSE));
    CHECK(!AppHost_MustTell(FALSE, ERROR_CANCELLED, FALSE));

    /* PMShell was not asked. */
    CHECK(!AppHost_MustTell(TRUE, ERROR_TIMEOUT, FALSE));
    CHECK(!AppHost_MustTell(TRUE, ERROR_FILE_NOT_FOUND, FALSE));
}

/* As the timer would, until the host is ended or it is clear that it stays. */
static void LetTheHostEnd(void)
{
    int cEnds = g_outside.cHostEnds;
    UINT i;

    g_outside.fAppHostIdle = TRUE;
    for (i = 0; i < 100 && g_outside.cHostEnds == cEnds; i++)
        AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_INT(g_outside.cHostEnds, cEnds + 1);
    g_outside.fAppHostIdle = FALSE;
}

static void TickBackground(HWND hwndDlg)
{
    HWND hwndBox = GetDlgItem(hwndDlg, IDC_BACKGROUNDAPPS);

    Dialog_ChooseTab(hwndDlg, IDC_SETTINGSTABS, 3);     /* Shell */
    s_fShown = (GetWindowLongW(hwndBox, GWL_STYLE) & WS_VISIBLE) != 0;
    s_fTicked = IsDlgButtonChecked(hwndDlg, IDC_BACKGROUNDAPPS) == BST_CHECKED;
    CheckDlgButton(hwndDlg, IDC_BACKGROUNDAPPS, s_fTicked ? BST_UNCHECKED : BST_CHECKED);
    Dialog_Press(hwndDlg, IDOK);
}

/* An app that brings messages with its window closed needs the host. Without the box it ends, as it always did. */
static void the_host_stays_if_the_user_wants_apps_in_the_background(void)
{
    int cEnds;
    UINT i;

    Fixture_Reset();
    g_outside.fHasAppHost = TRUE;
    PressF3(TickBackground);
    CHECK(s_fShown);
    CHECK(!s_fTicked);
    CHECK_INT(GetPrivateProfileIntW(L"Settings", L"BackgroundApps", 0, Fixture_Path(L"pmshell.ini")), 1);

    cEnds = g_outside.cHostEnds;
    g_outside.fAppHostIdle = TRUE;
    for (i = 0; i < 100; i++)
        AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_INT(g_outside.cHostEnds, cEnds);

    PressF3(TickBackground);
    CHECK(s_fTicked);
    LetTheHostEnd();
}

/* A song opened in Explorer or a browser: PMShell is not asked, and the app waits for a window. */
static void an_app_opened_by_another_program_gets_its_window(void)
{
    Fixture_Reset();
    AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_STR(g_outside.szApp, L"");

    g_outside.pszWaitingApp = c_szTerminal;
    AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_STR(g_outside.szApp, c_szTerminal);
    CHECK_INT(g_outside.cAppsHelped, 1);
    LetTheHostEnd();
}

/* Or the host would come and go for ever. */
static void one_that_never_shows_a_window_is_given_up(void)
{
    static const WCHAR c_szOther[] = L"shell:AppsFolder\\Test.Paint_0123456789abc!Paint";
    UINT i;

    Fixture_Reset();
    for (i = 0; i < 3; i++)
    {
        g_outside.szApp[0] = L'\0';
        g_outside.pszWaitingApp = c_szOther;
        AppWatch_OnTimer(IDT_APPWATCH);
        CHECK_STR(g_outside.szApp, i < 2 ? c_szOther : L"");
        if (i < 2)
            LetTheHostEnd();
    }

    g_outside.pszWaitingApp = c_szTerminal;
    AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_STR(g_outside.szApp, c_szTerminal);
    LetTheHostEnd();
}

/*
 * Several apps that only did some work in the background took turns, and each
 * made the one before forgotten: every few minutes the host came and went.
 */
static void those_that_take_turns_are_given_up_too(void)
{
    static const WCHAR *const c_apszApps[] = {
        L"shell:AppsFolder\\Test.Feedback_0123456789abc!App",
        L"shell:AppsFolder\\Test.Weather_0123456789abc!App",
        L"shell:AppsFolder\\Test.Mail_0123456789abc!App",
    };
    UINT i, iApp;

    Fixture_Reset();
    for (i = 0; i < 4; i++)
    {
        for (iApp = 0; iApp < ARRAYSIZE(c_apszApps); iApp++)
        {
            g_outside.szApp[0] = L'\0';
            g_outside.pszWaitingApp = c_apszApps[iApp];
            AppWatch_OnTimer(IDT_APPWATCH);
            CHECK_STR(g_outside.szApp, i < 2 ? c_apszApps[iApp] : L"");
            if (i < 2)
                LetTheHostEnd();
        }
    }
}

/* A song in the player that had only looked for news before. */
static void one_that_was_given_up_is_helped_when_it_waits_long(void)
{
    static const WCHAR c_szPlayer[] = L"shell:AppsFolder\\Test.Player_0123456789abc!App";
    UINT i;

    Fixture_Reset();
    for (i = 0; i < 6; i++)
    {
        g_outside.szApp[0] = L'\0';
        g_outside.fWaitsLong = FALSE;
        g_outside.pszWaitingApp = c_szPlayer;
        AppWatch_OnTimer(IDT_APPWATCH);
        CHECK_STR(g_outside.szApp, i < 2 ? c_szPlayer : L"");

        g_outside.szApp[0] = L'\0';
        g_outside.fWaitsLong = TRUE;
        g_outside.pszWaitingApp = c_szPlayer;
        AppWatch_OnTimer(IDT_APPWATCH);
        CHECK_STR(g_outside.szApp, i >= 2 && i < 4 ? c_szPlayer : L"");
        if (i < 4)
            LetTheHostEnd();
    }
}

/* It runs under the name of the app whose work it does, and never has a window. */
static void what_windows_runs_in_the_background_is_no_waiting_app(void)
{
    CHECK(AppHost_IsHelper(L"backgroundTaskHost.exe"));
    CHECK(AppHost_IsHelper(L"RuntimeBroker.exe"));
    CHECK(!AppHost_IsHelper(L"Microsoft.Media.Player.exe"));
    CHECK(!AppHost_IsHelper(L"WWAHost.exe"));
}

void Tests_Apps(void)
{
    Test_Suite("The Windows Apps group");

    RUN(there_is_no_such_group_until_the_user_wants_it);
    RUN(it_is_only_offered_where_apps_can_run);
    RUN(enter_opens_the_app);
    RUN(what_needs_a_file_says_that_there_is_none);
    RUN(it_is_on_f6_but_no_item_can_go_there);
    RUN(f5_reads_the_apps_again_and_keeps_your_place);
    RUN(the_search_finds_apps_too);
    RUN(an_app_that_does_not_open_is_told);
    RUN(an_app_that_is_there_is_not_told_as_missing);
    RUN(the_host_stays_if_the_user_wants_apps_in_the_background);
    RUN(an_app_opened_by_another_program_gets_its_window);
    RUN(one_that_never_shows_a_window_is_given_up);
    RUN(those_that_take_turns_are_given_up_too);
    RUN(one_that_was_given_up_is_helped_when_it_waits_long);
    RUN(what_windows_runs_in_the_background_is_no_waiting_app);
}
