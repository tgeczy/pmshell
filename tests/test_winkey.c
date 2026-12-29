/*
 * TEST_WINKEY.C
 *   The Windows key by itself. The keyboard is never watched here: the
 *   keys are told to the part that decides, and the frame gets the
 *   message it would get.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "hotkeys.h"
#include "settings.h"
#include "winkey.h"
#include "workspace.h"

static BOOL Down(UINT vkKey)   { return WinKey_IsTap(vkKey, TRUE, FALSE, FALSE); }
static BOOL Repeat(UINT vkKey) { return WinKey_IsTap(vkKey, TRUE, TRUE, FALSE); }
static BOOL Up(UINT vkKey)     { return WinKey_IsTap(vkKey, FALSE, TRUE, FALSE); }

static void the_windows_key_counts_when_it_is_let_go_alone(void)
{
    CHECK(!Down(VK_LWIN));
    CHECK(Up(VK_LWIN));

    CHECK(!Down(VK_RWIN));
    CHECK(!Repeat(VK_RWIN));
    CHECK(Up(VK_RWIN));

    /* The key before it is let go late, as in fast typing. */
    Down('A');
    Down(VK_LWIN);
    Up('A');
    CHECK(Up(VK_LWIN));
}

static void with_another_key_it_does_not_count(void)
{
    Down(VK_LWIN);
    CHECK(!Down('R'));
    CHECK(!Up('R'));
    CHECK(!Repeat(VK_LWIN));
    CHECK(!Up(VK_LWIN));

    Down(VK_LWIN);
    Down(VK_CONTROL);
    CHECK(!Up(VK_LWIN));

    WinKey_IsTap(VK_LWIN, TRUE, FALSE, TRUE);
    CHECK(!Up(VK_LWIN));
}

/* Windows+L: the key is let go on the lock screen, where nobody tells us. */
static void a_release_that_was_missed_does_no_harm(void)
{
    Down(VK_LWIN);
    Down('L');
    CHECK(!Down(VK_LWIN));
    CHECK(Up(VK_LWIN));
}

/* Reported by a user: with NVDA controlling another computer, the key opened PMShell on this one too. */
static void a_key_that_another_program_kept_does_not_count(void)
{
    /* Windows was never told that it is down, so it is not down when it is let go. */
    Down(VK_LWIN);
    CHECK(!WinKey_IsTap(VK_LWIN, FALSE, FALSE, FALSE));

    Down(VK_LWIN);
    CHECK(Up(VK_LWIN));
}

static void PressWinKey(void)
{
    SendMessageW(g_hwndFrame, WM_WINKEY, 0, 0);
    Pump();
}

static void it_brings_pmshell_forward(void)
{
    HWND hwndOther;

    Fixture_Reset();
    g_settings.nWinKey = WINKEY_PROGRAMS;
    hwndOther = CreateWindowW(L"STATIC", L"Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    SetActiveWindow(hwndOther);
    PressWinKey();
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    DestroyWindow(hwndOther);
}

static void in_pmshell_it_goes_to_the_current_group(void)
{
    Fixture_Reset();
    g_settings.nWinKey = WINKEY_PROGRAMS;
    Key('F', WITH_CTRL);
    CHECK_STR(Focus(), L"find box");
    PressWinKey();
    CHECK_STR(Focus(), L"list of Main");
    CHECK_INT(g_outside.cSwitches, 0);
}

/* The Desktop is where files are; whoever presses the key wants to start something. */
static void from_the_desktop_it_goes_to_the_programs_open_before(void)
{
    SHCreateDirectoryExW(NULL, Fixture_Path(L"desktop"), NULL);
    CHECK(Fixture_MakeFile(L"desktop\\Report.doc"));
    Fixture_Reset();
    if (Group(L"Desktop") == NULL)
    {
        CHECK(!"there is no Desktop");
        return;
    }

    g_settings.nWinKey = WINKEY_PROGRAMS;
    Workspace_VisitGroup(Group(L"Games"));
    Workspace_VisitGroup(Group(L"Desktop"));
    CHECK_STR(Focus(), L"list of Desktop");
    PressWinKey();
    CHECK_STR(Focus(), L"list of Games");

    /* From another program: Games is current before PMShell comes to the front. */
    Workspace_VisitGroup(Group(L"Desktop"));
    g_outside.fBehind = TRUE;
    PressWinKey();
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    CHECK_STR(ActiveGroup(), L"Games");

    /* Reading everything again makes each window current for a moment. */
    Workspace_VisitGroup(Group(L"Accessories"));
    Workspace_VisitGroup(Group(L"Games"));
    Workspace_VisitGroup(Group(L"Desktop"));
    Key(VK_F5, 0);
    CHECK_STR(ActiveGroup(), L"Desktop");
    PressWinKey();
    CHECK_STR(Focus(), L"list of Games");

    /* Also when groups take each other's place, and so Games was put away. */
    g_outside.fBehind = FALSE;
    g_settings.fOwnWindows = FALSE;
    Workspace_VisitGroup(Group(L"Desktop"));
    PressWinKey();
    CHECK_STR(Focus(), L"list of Games");

    DeleteFileW(Fixture_Path(L"desktop\\Report.doc"));
    RemoveDirectoryW(Fixture_Path(L"desktop"));
    Fixture_Reset();
    CHECK(Group(L"Desktop") == NULL);
    g_settings.nWinKey = WINKEY_NOTHING;
}

static void it_can_go_to_the_find_box(void)
{
    Fixture_Reset();
    g_settings.nWinKey = WINKEY_FIND;
    PressWinKey();
    CHECK_STR(Focus(), L"find box");

    /* Once more, and it is not a dead key. */
    PressWinKey();
    CHECK_STR(Focus(), L"list of Main");
    PressWinKey();
    CHECK_STR(Focus(), L"find box");
    g_settings.nWinKey = WINKEY_NOTHING;
}

/* Reported by a user: minimized when the program started, PMShell came back with the keyboard in the group. */
static void it_goes_to_the_find_box_of_a_minimized_pmshell(void)
{
    Fixture_Reset();
    g_settings.nWinKey = WINKEY_FIND;
    ShowWindow(g_hwndFrame, SW_MINIMIZE);
    Pump();
    g_outside.fBehind = TRUE;
    PressWinKey();
    CHECK(!IsIconic(g_hwndFrame));
    CHECK_STR(Focus(), L"find box");

    ShowWindow(g_hwndFrame, SW_RESTORE);
    Pump();
    g_settings.nWinKey = WINKEY_NOTHING;
}

/* Pressed by accident, the key takes one back by itself, as Windows+D does. */
static void once_more_it_goes_back_to_the_program_it_was_pressed_in(void)
{
    static const int c_anChoices[] = { WINKEY_PROGRAMS, WINKEY_FIND };
    HWND hwndOther = CreateWindowW(L"STATIC", L"Other", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_anChoices); i++)
    {
        Fixture_Reset();
        g_settings.nWinKey = c_anChoices[i];
        SetActiveWindow(g_hwndFrame);
        g_outside.hwndFront = hwndOther;
        g_outside.fBehind = TRUE;
        PressWinKey();
        CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);

        g_outside.hwndFront = g_hwndFrame;
        g_outside.fBehind = FALSE;
        PressWinKey();
        CHECK(g_outside.hwndSwitchedTo == hwndOther);
        CHECK_INT(g_outside.cSwitches, 2);

        /* Who went on to another program and came back by other means stays. */
        g_outside.hwndFront = hwndOther;
        g_outside.fBehind = TRUE;
        PressWinKey();
        SendMessageW(g_hwndFrame, WM_ACTIVATEAPP, FALSE, 0);
        g_outside.fBehind = FALSE;
        PressWinKey();
        CHECK_INT(g_outside.cSwitches, 3);
    }

    DestroyWindow(hwndOther);
    g_settings.nWinKey = WINKEY_NOTHING;
}

/* For who leaves the setting off. In Explorer it cleared the way to the desktop. */
/* Started behind another program, PMShell has an active window all the same, but not in front. */
static void windows_m_works_right_after_a_start_behind_another_program(void)
{
    Fixture_Reset();
    CHECK(GetActiveWindow() == g_hwndFrame);
    g_outside.fBehind = TRUE;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_PMSHELL, 0);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
}

static void windows_m_brings_pmshell_forward_without_a_setting(void)
{
    HWND hwndOther;

    Fixture_Reset();
    g_settings.nWinKey = WINKEY_NOTHING;
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_PMSHELL], MOD_WIN);
    CHECK(!g_outside.fWinKeyWatched);

    hwndOther = CreateWindowW(L"STATIC", L"Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    SetActiveWindow(hwndOther);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_PMSHELL, 0);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    DestroyWindow(hwndOther);

    HotKeys_Take(FALSE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_PMSHELL], 0);
}

/*
 * What runs apps without Explorer brings Microsoft's Start menu, and that
 * keeps the keyboard. So there the key is watched whatever the setting is;
 * with the setting off it just does nothing.
 */
static void where_apps_can_run_the_key_never_opens_microsofts_start(void)
{
    HWND hwndOther;

    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    g_outside.fHasAppHost = TRUE;
    HotKeys_Take(TRUE);
    CHECK_INT(g_settings.nWinKey, WINKEY_NOTHING);
    CHECK(g_outside.fWinKeyWatched);

    hwndOther = CreateWindowW(L"STATIC", L"Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 9, 9, NULL, NULL, NULL, NULL);
    SetActiveWindow(hwndOther);
    PressWinKey();
    CHECK_INT(g_outside.cSwitches, 0);
    DestroyWindow(hwndOther);

    HotKeys_Take(FALSE);
    CHECK(!g_outside.fWinKeyWatched);
}

static void windows_i_opens_settings(void)
{
    Fixture_Reset();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SETTINGS], MOD_WIN);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SETTINGS, 0);
    CHECK_STR(g_outside.szApp, L"ms-settings:");
}

static void Tick(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_WINKEY, CB_SETCURSEL, WINKEY_PROGRAMS, 0);
    Dialog_Press(hwndDlg, IDOK);
}

static void Untick(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_WINKEY, CB_SETCURSEL, WINKEY_NOTHING, 0);
    Dialog_Press(hwndDlg, IDOK);
}

static void PressF3(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
}

static void it_is_a_setting_that_works_at_once(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    CHECK_INT(g_settings.nWinKey, WINKEY_NOTHING);

    PressF3(Tick);
    CHECK_INT(g_settings.nWinKey, WINKEY_PROGRAMS);
    CHECK(g_outside.fWinKeyWatched);
    CHECK_INT(g_outside.cMessages, 0);

    PressF3(Untick);
    CHECK_INT(g_settings.nWinKey, WINKEY_NOTHING);
    CHECK(!g_outside.fWinKeyWatched);
}

/* Beside Explorer the key is the Start button's. The setting waits. */
static void beside_explorer_the_key_is_left_alone(void)
{
    Fixture_Reset();
    PressF3(Tick);
    CHECK_INT(g_settings.nWinKey, WINKEY_PROGRAMS);
    CHECK(!g_outside.fWinKeyWatched);

    HotKeys_Take(TRUE);
    CHECK(g_outside.fWinKeyWatched);
    HotKeys_Take(FALSE);
    CHECK(!g_outside.fWinKeyWatched);

    g_settings.nWinKey = WINKEY_NOTHING;
    HotKeys_Take(TRUE);
    CHECK(!g_outside.fWinKeyWatched);
    HotKeys_Take(FALSE);
    Settings_SaveOptions();
}

static BOOL s_fTickedAfter;
static BOOL s_fStillOpen;

static void TickAndLook(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_WINKEY, CB_SETCURSEL, WINKEY_PROGRAMS, 0);
    SendMessageW(hwndDlg, WM_COMMAND, IDOK, 0);
    s_fTickedAfter = SendDlgItemMessageW(hwndDlg, IDC_WINKEY, CB_GETCURSEL, 0, 0) != WINKEY_NOTHING;
    s_fStillOpen = GetFocus() == GetDlgItem(hwndDlg, IDC_WINKEY);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_program_that_has_the_key_is_named(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    g_outside.pszWinKeyHolder = L"Open-Shell";

    PressF3(TickAndLook);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Open-Shell is holding the Windows key") != NULL);
    CHECK(!s_fTickedAfter);
    CHECK(s_fStillOpen);
    CHECK_INT(g_settings.nWinKey, WINKEY_NOTHING);
    CHECK(!g_outside.fWinKeyWatched);
}

void Tests_WinKey(void)
{
    RUN(the_windows_key_counts_when_it_is_let_go_alone);
    RUN(with_another_key_it_does_not_count);
    RUN(a_release_that_was_missed_does_no_harm);
    RUN(a_key_that_another_program_kept_does_not_count);
    RUN(it_brings_pmshell_forward);
    RUN(in_pmshell_it_goes_to_the_current_group);
    RUN(from_the_desktop_it_goes_to_the_programs_open_before);
    RUN(it_can_go_to_the_find_box);
    RUN(it_goes_to_the_find_box_of_a_minimized_pmshell);
    RUN(once_more_it_goes_back_to_the_program_it_was_pressed_in);
    RUN(windows_m_brings_pmshell_forward_without_a_setting);
    RUN(windows_m_works_right_after_a_start_behind_another_program);
    RUN(where_apps_can_run_the_key_never_opens_microsofts_start);
    RUN(windows_i_opens_settings);
    RUN(it_is_a_setting_that_works_at_once);
    RUN(beside_explorer_the_key_is_left_alone);
    RUN(a_program_that_has_the_key_is_named);
}
