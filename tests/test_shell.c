/*
 * TEST_SHELL.C
 *   PMShell in place of Explorer. The registry, the startup programs and
 *   Explorer itself are stand-ins here.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "logon.h"
#include "settings.h"
#include "shell.h"

/* Signs in with PMShell as the shell; nAnswer is what the user says when asked to keep it. */
static void SignIn(BOOL fKept, int nAnswer)
{
    Fixture_Reset();
    g_settings.fShellKept = fKept;
    g_outside.nAnswer = nAnswer;
    CHECK(Logon_SetShell());
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    Shell_Arriving();
    CHECK_STR(g_outside.szShell, L"");
    Shell_Arrived();
}

static void a_first_time_is_kept_only_when_the_user_says_so(void)
{
    SignIn(FALSE, IDYES);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);
    CHECK(g_settings.fShellKept);
    CHECK_INT(g_outside.cStarted, 0);

    SignIn(FALSE, IDNO);
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK(!g_settings.fShellKept);
    CHECK_STR(g_outside.szStarted, L"explorer.exe");
}

static void once_kept_it_does_not_ask_again(void)
{
    SignIn(TRUE, IDNO);
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);
}

static void a_pmshell_that_cannot_start_leaves_explorer(void)
{
    Fixture_Reset();
    g_settings.fShellKept = TRUE;
    Logon_SetShell();

    Shell_Arriving();
    Shell_GiveUp();
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK_STR(g_outside.szStarted, L"explorer.exe");
}

static void what_starts_with_windows_is_started_once(void)
{
    Fixture_Reset();
    g_settings.fShellKept = TRUE;
    CHECK(CreateDirectoryW(Fixture_Path(L"user\\Startup"), NULL));
    CHECK(CreateDirectoryW(Fixture_Path(L"common\\Startup"), NULL));
    CHECK(Fixture_MakeFile(L"user\\Startup\\Mine.lnk"));
    CHECK(Fixture_MakeFile(L"user\\Startup\\Off.lnk"));
    CHECK(Fixture_MakeFile(L"common\\Startup\\Shared.lnk"));
    lstrcpyW(g_outside.szSwitchedOff, L"Off.lnk");
    g_outside.apszRun[0] = L"one.exe";
    g_outside.apszRun[1] = L"";
    g_outside.apszRun[2] = L"three.exe -x";

    Shell_Arrived();
    CHECK_INT(g_outside.cStarted, 2);
    CHECK_STR(g_outside.szStarted, L"three.exe -x");
    CHECK_INT(g_outside.cLaunches, 2);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"user\\Startup\\Mine.lnk"));

    g_outside.fNotFirstTime = TRUE;
    Shell_Arrived();
    CHECK_INT(g_outside.cStarted, 2);
    CHECK_INT(g_outside.cLaunches, 2);
}

static void windows_r_opens_the_run_dialog(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_HOTKEY, 1, MAKELPARAM(MOD_WIN, 'R'));
    CHECK_INT(g_outside.cRunDialogs, 1);
}

static void Cancel(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void alt_f4_on_the_shell_asks_to_exit_windows(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;

    OnNextDialog(Cancel);
    SendMessageW(g_hwndFrame, WM_CLOSE, 0, 0);
    CHECK(DialogCameUp());
    CHECK(IsWindow(g_hwndFrame));
    CHECK_INT(g_outside.cExits, 0);
}

/* ---- The choice on F3 ---- */

static void ChooseShell(HWND hwndDlg)
{
    CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_SHELL, IDC_LOGON_SHELL);
    Dialog_Press(hwndDlg, IDOK);

    /* Still open if the user went back on it. */
    if (IsWindow(hwndDlg) && g_outside.szShell[0] == L'\0')
        Dialog_Press(hwndDlg, IDCANCEL);
}

static void F3AndChooseShell(void)
{
    OnNextDialog(ChooseShell);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
}

static void choosing_it_explains_first_and_starts_a_trial(void)
{
    Fixture_Reset();
    g_settings.fShellKept = TRUE;
    F3AndChooseShell();
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);
    CHECK(!g_settings.fShellKept);

    Fixture_Reset();
    g_outside.nAnswer = IDCANCEL;
    F3AndChooseShell();
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
}

static void when_it_is_refused_pmshell_opens_after_logon(void)
{
    Fixture_Reset();
    g_outside.fShellRefused = TRUE;
    F3AndChooseShell();
    CHECK_INT(g_outside.cMessages, 2);
    CHECK_INT(Logon_GetChoice(), LOGON_PMSHELL);
}

void Tests_Shell(void)
{
    Test_Suite("In place of Explorer");

    RUN(a_first_time_is_kept_only_when_the_user_says_so);
    RUN(once_kept_it_does_not_ask_again);
    RUN(a_pmshell_that_cannot_start_leaves_explorer);
    RUN(what_starts_with_windows_is_started_once);
    RUN(windows_r_opens_the_run_dialog);
    RUN(alt_f4_on_the_shell_asks_to_exit_windows);
    RUN(choosing_it_explains_first_and_starts_a_trial);
    RUN(when_it_is_refused_pmshell_opens_after_logon);

    g_settings.fShellKept = FALSE;
}
