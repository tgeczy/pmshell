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
#include "apphost.h"
#include "hotkeys.h"
#include "itemops.h"
#include "logon.h"
#include "resource.h"
#include "settings.h"
#include "shell.h"
#include "util.h"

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

/* Explorer, and Microsoft's host of the apps, start them again when they find no mark. */
static void the_startup_programs_are_marked_before_they_start(void)
{
    Fixture_Reset();
    g_settings.fShellKept = TRUE;
    g_outside.apszRun[0] = L"one.exe";

    Shell_Arrived();
    CHECK_INT(g_outside.cClaims, 1);
    CHECK_INT(g_outside.cStartedAtClaim, 0);
    CHECK_INT(g_outside.cStarted, 1);

    g_outside.fNotFirstTime = TRUE;
    Shell_Arrived();
    CHECK_INT(g_outside.cClaims, 1);
}

static HWND MakeAppWindow(void)
{
    WNDCLASSW wc;

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"ApplicationFrameWindow";
    RegisterClassW(&wc);
    return CreateWindowExW(0, wc.lpszClassName, L"An app", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0, 0, 200, 100, NULL, NULL, wc.hInstance, NULL);
}

static void Ticks(int c)
{
    while (c-- > 0)
        SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);
}

static void the_host_of_apps_ends_when_the_last_app_is_closed(void)
{
    HWND hwndApp;

    SignIn(TRUE, IDOK);
    g_outside.fAppHostIdle = TRUE;
    hwndApp = MakeAppWindow();
    CHECK(hwndApp != NULL);

    Ticks(10);
    CHECK_INT(g_outside.cHostEnds, 0);

    ShowWindow(hwndApp, SW_SHOWMINNOACTIVE);
    Ticks(10);
    CHECK_INT(g_outside.cHostEnds, 0);

    DestroyWindow(hwndApp);
    Ticks(1);
    CHECK_INT(g_outside.cHostEnds, 0);
    Ticks(2);
    CHECK_INT(g_outside.cHostEnds, 1);
}

static void the_host_of_apps_stays_while_an_app_is_on_its_way(void)
{
    SignIn(TRUE, IDOK);
    g_outside.fAppHostIdle = TRUE;
    Ticks(2);
    g_outside.fAppHostIdle = FALSE;
    Ticks(10);
    g_outside.fAppHostIdle = TRUE;
    Ticks(2);
    CHECK_INT(g_outside.cHostEnds, 0);
    Ticks(1);
    CHECK_INT(g_outside.cHostEnds, 1);
}

/* With the host in place Explorer would open a folder, and not be the shell. */
static void the_host_of_apps_ends_before_explorer_starts(void)
{
    SignIn(FALSE, IDNO);
    CHECK_STR(g_outside.szStarted, L"explorer.exe");
    CHECK_INT(g_outside.cHostEnds, 1);
    CHECK_INT(g_outside.cStartedAtHostEnd, 0);

    Fixture_Reset();
    Shell_GiveUp();
    CHECK_INT(g_outside.cHostEnds, 1);
    CHECK_INT(g_outside.cStartedAtHostEnd, 0);
}

static void windows_r_opens_the_run_dialog(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_HOTKEY, 1, MAKELPARAM(MOD_WIN, 'R'));
    CHECK_INT(g_outside.cRunDialogs, 1);
}

/* The tests have no File Manager beside them unless one is made. */
static void MakeFileManager(WCHAR *pszOut, BOOL *pfMade)
{
    HANDLE hFile;

    Items_GetFileManager(pszOut, MAX_PATH);
    hFile = CreateFileW(pszOut, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    *pfMade = hFile != INVALID_HANDLE_VALUE;
    if (*pfMade)
        CloseHandle(hFile);
}

static void folders_open_in_file_manager_only_while_pmshell_is_kept(void)
{
    WCHAR szFileManager[MAX_PATH];
    BOOL fMade;

    MakeFileManager(szFileManager, &fMade);

    SignIn(FALSE, IDNO);
    CHECK_STR(g_outside.szFolderOpener, L"");

    SignIn(TRUE, IDOK);
    CHECK_STR(g_outside.szFolderOpener, szFileManager);

    Shell_Arriving();
    CHECK_STR(g_outside.szFolderOpener, L"");

    SignIn(TRUE, IDOK);
    CHECK(Logon_SetChoice(LOGON_EXPLORER));
    CHECK_STR(g_outside.szFolderOpener, L"");

    if (fMade)
        DeleteFileW(szFileManager);
}

static void typing_pmshell_starts_the_shell_again(void)
{
    WCHAR szSelf[MAX_PATH];

    GetModuleFileNameW(NULL, szSelf, ARRAYSIZE(szSelf));
    SignIn(TRUE, IDOK);
    CHECK_STR(g_outside.szRunName, szSelf);

    /* It was ended in Task Manager and typed there: no /shell on the command line. */
    g_outside.fIsShell = TRUE;
    CHECK(Shell_WasAsked());

    /* Beside Explorer it is an ordinary program, whatever the next sign-in brings. */
    g_outside.fIsShell = FALSE;
    CHECK(!Shell_WasAsked());

    CHECK(Logon_SetChoice(LOGON_EXPLORER));
    CHECK_STR(g_outside.szRunName, L"");
    g_outside.fIsShell = TRUE;
    CHECK(!Shell_WasAsked());
}

static void restart_starts_the_same_pmshell_once(void)
{
    WCHAR szCommand[MAX_PATH + 16];

    Fixture_Reset();
    Shell_RestartIfWanted();
    CHECK_INT(g_outside.cStarted, 0);

    g_outside.fIsShell = TRUE;
    CHECK(Logon_GetCommand(TRUE, szCommand, ARRAYSIZE(szCommand)));
    Shell_WantRestart();
    Shell_RestartIfWanted();
    Shell_RestartIfWanted();
    CHECK_INT(g_outside.cStarted, 1);
    CHECK_STR(g_outside.szStarted, szCommand);
}

/* It takes the shell window, and PMShell is the shell all the same. */
static void the_host_of_modern_apps_is_known_by_its_program(void)
{
    WCHAR szSelf[MAX_PATH];
    WCHAR szProgram[MAX_PATH];

    GetModuleFileNameW(NULL, szSelf, ARRAYSIZE(szSelf));
    Window_GetProgram(g_hwndFrame, szProgram, ARRAYSIZE(szProgram));
    CHECK_STR(szProgram, PathFindFileNameW(szSelf));

    CHECK(AppHost_IsProgram(L"ShellAppRuntime.exe"));
    CHECK(AppHost_IsProgram(L"shellappruntime.EXE"));
    CHECK(!AppHost_IsProgram(L"explorer.exe"));
    CHECK(!AppHost_IsProgram(L""));
    CHECK(!AppHost_Owns(g_hwndFrame));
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

static void if_explorer_does_not_start_pmshell_goes_on(void)
{
    Fixture_Reset();
    g_settings.fShellKept = FALSE;
    g_outside.nAnswer = IDNO;
    g_outside.fStartFails = TRUE;
    CHECK(Logon_SetShell());
    Shell_Arriving();
    Shell_Arrived();
    CHECK_INT(g_outside.cMessages, 2);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_RUN], MOD_WIN);
    CHECK(g_outside.fToastsWatched);
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
}

/* A trial that does not ask would keep a shell that may be silent. */
static void there_is_no_trial_while_an_old_yes_cannot_be_forgotten(void)
{
    Fixture_Reset();
    g_settings.fShellKept = TRUE;
    CHECK(Settings_SaveOptions());
    CHECK(SetFileAttributesW(Fixture_Path(L"pmshell.ini"), FILE_ATTRIBUTE_READONLY));
    F3AndChooseShell();
    CHECK(SetFileAttributesW(Fixture_Path(L"pmshell.ini"), FILE_ATTRIBUTE_NORMAL));
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK(StrStrW(g_outside.szMessage, L"pmshell.ini") != NULL);
}

static void a_choice_that_cannot_be_made_changes_nothing(void)
{
    WCHAR szShell[MAX_PATH + 16];

    Fixture_Reset();
    CHECK(Logon_SetChoice(LOGON_SHELL));
    lstrcpyW(g_outside.szFolderOpener, L"winfile.exe");
    lstrcpyW(szShell, g_outside.szShell);

    /* A folder in the shortcut's place: neither to be written over nor deleted as a file. */
    CreateDirectoryW(Fixture_Path(L"user\\Startup"), NULL);
    CHECK(CreateDirectoryW(Fixture_Path(L"user\\Startup\\PMShell.lnk"), NULL));
    CHECK(!Logon_SetChoice(LOGON_PMSHELL));
    CHECK_STR(g_outside.szShell, szShell);
    CHECK_STR(g_outside.szFolderOpener, L"winfile.exe");
    CHECK(!Logon_SetChoice(LOGON_EXPLORER));
    CHECK_STR(g_outside.szShell, szShell);
    CHECK_STR(g_outside.szFolderOpener, L"winfile.exe");
}

static void ChooseExplorerAndGiveUp(HWND hwndDlg)
{
    CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_SHELL, IDC_LOGON_EXPLORER);
    Dialog_Press(hwndDlg, IDOK);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static DWORD SizeOf(const WCHAR *pszFile)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;

    return GetFileAttributesExW(pszFile, GetFileExInfoStandard, &fad) ? fad.nFileSizeLow : 0;
}

/* The shortcut may be the user's own, with switches we know nothing of. */
static void a_refused_choice_keeps_the_shortcut_and_the_yes(void)
{
    DWORD cb;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Startup"), NULL);
    CHECK(Fixture_MakeFile(L"user\\Startup\\PMShell.lnk"));
    cb = SizeOf(Fixture_Path(L"user\\Startup\\PMShell.lnk"));
    g_settings.fShellKept = TRUE;
    CHECK(Settings_SaveOptions());

    g_outside.fShellStays = TRUE;
    CHECK(!Logon_SetChoice(LOGON_EXPLORER));
    CHECK(PathFileExistsW(Fixture_Path(L"user\\Startup\\PMShell.lnk")));
    CHECK_INT(SizeOf(Fixture_Path(L"user\\Startup\\PMShell.lnk")), cb);

    OnNextDialog(ChooseExplorerAndGiveUp);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK(g_settings.fShellKept);
    CHECK_INT(GetPrivateProfileIntW(L"Settings", L"ShellKept", 0, Fixture_Path(L"pmshell.ini")), 1);
    g_outside.fShellStays = FALSE;
}

void Tests_Shell(void)
{
    Test_Suite("In place of Explorer");

    RUN(a_first_time_is_kept_only_when_the_user_says_so);
    RUN(once_kept_it_does_not_ask_again);
    RUN(a_pmshell_that_cannot_start_leaves_explorer);
    RUN(what_starts_with_windows_is_started_once);
    RUN(the_startup_programs_are_marked_before_they_start);
    RUN(the_host_of_apps_ends_when_the_last_app_is_closed);
    RUN(the_host_of_apps_stays_while_an_app_is_on_its_way);
    RUN(the_host_of_apps_ends_before_explorer_starts);
    RUN(windows_r_opens_the_run_dialog);
    RUN(typing_pmshell_starts_the_shell_again);
    RUN(restart_starts_the_same_pmshell_once);
    RUN(folders_open_in_file_manager_only_while_pmshell_is_kept);
    RUN(the_host_of_modern_apps_is_known_by_its_program);
    RUN(alt_f4_on_the_shell_asks_to_exit_windows);
    RUN(choosing_it_explains_first_and_starts_a_trial);
    RUN(when_it_is_refused_pmshell_opens_after_logon);
    RUN(if_explorer_does_not_start_pmshell_goes_on);
    RUN(there_is_no_trial_while_an_old_yes_cannot_be_forgotten);
    RUN(a_choice_that_cannot_be_made_changes_nothing);
    RUN(a_refused_choice_keeps_the_shortcut_and_the_yes);

    g_settings.fShellKept = FALSE;
}
