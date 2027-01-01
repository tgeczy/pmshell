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
#include "shortcut.h"
#include "explorerwin.h"
#include "apphost.h"
#include "appwatch.h"
#include "crash.h"
#include "hotkeys.h"
#include "itemops.h"
#include "logon.h"
#include "rundlg.h"
#include "resource.h"
#include "settings.h"
#include "shell.h"
#include "util.h"

static void SignIn(void)
{
    Fixture_Reset();
    CHECK(Logon_SetShell());
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    Shell_Arriving();
    CHECK_STR(g_outside.szShell, L"");
    Shell_Arrived();
}

/* It was confirmed on F3. The next sign-in is PMShell's again only once it is up. */
static void it_is_the_shell_from_the_first_time_on_without_a_question(void)
{
    SignIn();
    CHECK_INT(g_outside.cMessages, 0);
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);
    CHECK_INT(g_outside.cStarted, 0);
}

static void a_pmshell_that_cannot_start_leaves_explorer(void)
{
    Fixture_Reset();
    Logon_SetShell();

    Shell_Arriving();
    Shell_GiveUp();
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK_STR(g_outside.szStarted, L"explorer.exe");
}

static void what_starts_with_windows_is_started_once(void)
{
    Fixture_Reset();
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

/* As main.c does it: both, one after the other. */
static void at_the_sign_in_the_startup_programs_start(void)
{
    Fixture_Reset();
    g_outside.apszRun[0] = L"one.exe";
    Shell_Arriving();
    Shell_Arrived();
    CHECK_INT(g_outside.cStarted, 1);

    Shell_Arriving();
    Shell_Arrived();
    CHECK_INT(g_outside.cStarted, 1);
}

/* That is done on a thread. */
static void WaitForOnce(void)
{
    int i;

    for (i = 0; i < 400 && !g_outside.fOnceDone; i++)
        Sleep(5);
    CHECK(g_outside.fOnceDone);
    Sleep(50);
    Pump();
}

static void what_is_to_run_once_does_and_shift_stops_the_rest(void)
{
    Fixture_Reset();
    g_outside.apszOnce[0] = L"finish.exe";
    g_outside.apszRun[0] = L"one.exe";
    Shell_Arrived();
    WaitForOnce();
    CHECK_INT(g_outside.cStarted, 2);
    CHECK_STR(g_outside.szStarted, L"one.exe");

    Fixture_Reset();
    g_outside.fShiftDown = TRUE;
    g_outside.apszOnce[0] = L"finish.exe";
    g_outside.apszRun[0] = L"one.exe";
    Shell_Arrived();
    WaitForOnce();
    CHECK_INT(g_outside.cStarted, 1);
    CHECK_STR(g_outside.szStarted, L"finish.exe");
}

/* Explorer, and Microsoft's host of the apps, start them again when they find no mark. */
static void the_startup_programs_are_marked_before_they_start(void)
{
    Fixture_Reset();
    g_outside.apszRun[0] = L"one.exe";

    Shell_Arrived();
    CHECK_INT(g_outside.cClaims, 1);
    CHECK_INT(g_outside.cStartedAtClaim, 0);
    CHECK_INT(g_outside.cStarted, 1);

    g_outside.fNotFirstTime = TRUE;
    Shell_Arrived();
    CHECK_INT(g_outside.cClaims, 1);
}

/* Windows decides whether it is heard; asked twice, it might come twice. */
static void windows_is_asked_once_for_the_sound_of_its_start(void)
{
    Fixture_Reset();
    Shell_Arrived();
    CHECK_INT(g_outside.cStartSounds, 1);
    CHECK_INT(g_outside.cStartSoundsAtReady, 1);

    g_outside.fNotFirstTime = TRUE;
    Shell_Arrived();
    CHECK_INT(g_outside.cStartSounds, 1);
}

/* On Windows XP Explorer would take it, with the first window it is asked for. */
static void the_shells_place_is_taken_before_anything_starts(void)
{
    Fixture_Reset();
    g_outside.apszRun[0] = L"one.exe";
    Shell_Arrived();
    CHECK(g_outside.fHasPlace);
    CHECK_INT(g_outside.cStartedAtPlace, 0);
    CHECK_INT(g_outside.cStarted, 1);

    g_outside.fIsShell = TRUE;
    CHECK(!Shell_RestartIfWanted());
    CHECK(g_outside.fHasPlace);

    /* The next PMShell finds it free. */
    Shell_WantRestart();
    CHECK(Shell_RestartIfWanted());
    CHECK(!g_outside.fHasPlace);
    CHECK_INT(g_outside.cStartedAtPlace, 1);
    CHECK_INT(g_outside.cStarted, 2);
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

    SignIn();
    g_outside.fAppHostIdle = TRUE;
    hwndApp = MakeAppWindow();
    CHECK(hwndApp != NULL);

    Ticks(2 * APPWATCH_IDLE_TICKS);
    CHECK_INT(g_outside.cHostEnds, 0);

    ShowWindow(hwndApp, SW_SHOWMINNOACTIVE);
    Ticks(2 * APPWATCH_IDLE_TICKS);
    CHECK_INT(g_outside.cHostEnds, 0);

    DestroyWindow(hwndApp);
    Ticks(APPWATCH_IDLE_TICKS - 1);
    CHECK_INT(g_outside.cHostEnds, 0);
    Ticks(1);
    CHECK_INT(g_outside.cHostEnds, 1);
}

static void the_host_of_apps_stays_while_an_app_is_on_its_way(void)
{
    SignIn();
    g_outside.fAppHostIdle = TRUE;
    Ticks(APPWATCH_IDLE_TICKS - 1);
    g_outside.fAppHostIdle = FALSE;
    Ticks(2 * APPWATCH_IDLE_TICKS);
    g_outside.fAppHostIdle = TRUE;
    Ticks(APPWATCH_IDLE_TICKS - 1);
    CHECK_INT(g_outside.cHostEnds, 0);
    Ticks(1);
    CHECK_INT(g_outside.cHostEnds, 1);
}

/* The program that opened it stays in front otherwise, and the app comes up behind it. */
static void an_app_another_program_opened_comes_to_the_front(void)
{
    const HWND hwndBrowser = GetDesktopWindow();
    HWND hwndApp;

    SignIn();
    g_outside.hwndFront = hwndBrowser;
    g_outside.pszWaitingApp = L"shell:AppsFolder\\Test.Cinema_0123456789abc!App";
    Ticks(3);
    CHECK_INT(g_outside.cSwitches, 0);

    hwndApp = MakeAppWindow();
    Ticks(3);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == hwndApp);
    DestroyWindow(hwndApp);

    /* Not if the user has gone somewhere else by then. */
    g_outside.pszWaitingApp = L"shell:AppsFolder\\Test.Cinema_0123456789abc!App";
    Ticks(1);
    g_outside.hwndFront = g_hwndFrame;
    hwndApp = MakeAppWindow();
    Ticks(3);
    CHECK_INT(g_outside.cSwitches, 1);
    DestroyWindow(hwndApp);
}

/* A message of PMShell had the keyboard. The program before it gets it back, and the app comes up behind that. */
static void settings_opened_from_a_message_come_to_the_front(void)
{
    const HWND hwndEditor = GetDesktopWindow();
    HWND hwndPlayer;
    HWND hwndApp;

    SignIn();
    hwndPlayer = MakeAppWindow();
    g_outside.hwndFront = g_hwndFrame;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_CLIPBOARD, 0);
    CHECK_STR(g_outside.szApp, L"ms-settings:clipboard");

    /* An app that was open already is not the one. */
    g_outside.hwndFront = hwndEditor;
    Ticks(2);
    CHECK_INT(g_outside.cSwitches, 0);

    hwndApp = MakeAppWindow();
    Ticks(2);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == hwndApp);
    DestroyWindow(hwndApp);
    DestroyWindow(hwndPlayer);
}

/* An app that was asked for never came. One that shows up much later has nothing to do with that. */
static void an_app_that_comes_much_later_is_left_where_it_is(void)
{
    HWND hwndApp;

    SignIn();
    g_outside.hwndFront = GetDesktopWindow();
    g_outside.pszWaitingApp = L"shell:AppsFolder\\Test.Cinema_0123456789abc!App";
    Ticks(APPWATCH_FRONT_TICKS + 2);

    hwndApp = MakeAppWindow();
    Ticks(3);
    CHECK_INT(g_outside.cSwitches, 0);
    DestroyWindow(hwndApp);
}

/* It only changes its page then, and no new window comes. */
static void settings_that_are_open_already_come_to_the_front_too(void)
{
    const HWND hwndEditor = GetDesktopWindow();

    SignIn();
    g_outside.hwndSettings = MakeAppWindow();
    g_outside.hwndFront = g_hwndFrame;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_CLIPBOARD, 0);
    g_outside.hwndFront = hwndEditor;
    Ticks(4);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_outside.hwndSettings);

    /* As when they came by themselves: once is enough. */
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_CLIPBOARD, 0);
    g_outside.hwndFront = g_outside.hwndSettings;
    Ticks(4);
    g_outside.hwndFront = hwndEditor;
    Ticks(4);
    CHECK_INT(g_outside.cSwitches, 1);
    DestroyWindow(g_outside.hwndSettings);
}

/* With the host in place Explorer would open a folder, and not be the shell. */
static void the_host_of_apps_ends_before_explorer_starts(void)
{
    Fixture_Reset();
    Shell_GiveUp();
    CHECK_STR(g_outside.szStarted, L"explorer.exe");
    CHECK_INT(g_outside.cHostEnds, 1);
    CHECK_INT(g_outside.cStartedAtHostEnd, 0);
}

static void Cancel(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDCANCEL);
}

static HWND s_hwndRun;
static BOOL s_fSecondRun;

static void PressRunAgain(HWND hwndDlg)
{
    s_hwndRun = hwndDlg;
    ShowWindow(hwndDlg, SW_SHOW);
    g_outside.hwndFront = g_hwndFrame;
    OnNextDialog(Cancel);
    RunDlg_Show(NULL);
    s_fSecondRun = DialogCameUp();
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* Found by hand: each press opened one more. */
static void there_is_one_run_dialog_at_most(void)
{
    Fixture_Reset();
    s_hwndRun = NULL;
    OnNextDialog(PressRunAgain);
    RunDlg_Show(NULL);
    CHECK(s_hwndRun != NULL);
    CHECK(!s_fSecondRun);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == s_hwndRun);

    /* Closed, it opens again. */
    OnNextDialog(Cancel);
    RunDlg_Show(NULL);
    CHECK(DialogCameUp());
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

static void folders_open_in_file_manager_only_while_pmshell_is_the_shell(void)
{
    WCHAR szFileManager[MAX_PATH];
    BOOL fMade;

    MakeFileManager(szFileManager, &fMade);

    SignIn();
    CHECK_STR(g_outside.szFolderOpener, szFileManager);
    CHECK(g_outside.fArchives);

    Shell_Arriving();
    CHECK_STR(g_outside.szFolderOpener, L"");
    CHECK(!g_outside.fArchives);

    SignIn();
    CHECK(g_outside.fArchives);
    CHECK(Logon_SetChoice(LOGON_EXPLORER));
    CHECK_STR(g_outside.szFolderOpener, L"");
    CHECK(!g_outside.fArchives);

    if (fMade)
        DeleteFileW(szFileManager);
}

static void typing_pmshell_starts_the_shell_again(void)
{
    WCHAR szSelf[MAX_PATH];

    GetModuleFileNameW(NULL, szSelf, ARRAYSIZE(szSelf));
    SignIn();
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

static void a_restart_keeps_what_was_chosen_on_f3_since(void)
{
    SignIn();
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    /* The same choice: it is made again after each start. */
    Shell_Arriving();
    Shell_Arrived();
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

    /* Explorer from the next sign-in on. PMShell stays the shell of this one, and does not take that back. */
    CHECK(Logon_SetChoice(LOGON_EXPLORER));
    Shell_Arriving();
    Shell_Arrived();
    CHECK_INT(Logon_GetChoice(), LOGON_EXPLORER);
    CHECK_STR(g_outside.szShell, L"");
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

static int s_iOpener, s_idLogon;

static void ChooseOpener(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_FOLDERS, CB_SETCURSEL, (WPARAM)s_iOpener, 0);
    if (s_idLogon != 0)
        CheckRadioButton(hwndDlg, IDC_LOGON_EXPLORER, IDC_LOGON_SHELL, s_idLogon);
    Dialog_Press(hwndDlg, IDOK);
}

static void F3AndChooseOpener(int iOpener, int idLogon)
{
    s_iOpener = iOpener;
    s_idLogon = idLogon;
    OnNextDialog(ChooseOpener);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
}

/* On Windows 7 nobody but the shell can be asked, and up to 0.5.3 nothing happened at all. */
static void show_in_folder_opens_what_is_chosen_on_f3(void)
{
    WCHAR szFileManager[MAX_PATH];
    BOOL fMade;

    MakeFileManager(szFileManager, &fMade);
    Fixture_Reset();
    Shell_Arrived();
    CHECK(g_outside.pfnShowInFolder != NULL);

    g_outside.pfnShowInFolder(L"C:\\Down loads\\a, b.zip");
    CHECK(StrStrW(g_outside.szStarted, L"\\winfile.exe\" /select \"C:\\Down loads\\a, b.zip\"") != NULL);

    g_settings.fFoldersInExplorer = TRUE;
    g_outside.pfnShowInFolder(L"C:\\Down loads\\a, b.zip");
    CHECK_STR(g_outside.szStarted, L"explorer.exe /select,\"C:\\Down loads\\a, b.zip\"");
    g_settings.fFoldersInExplorer = FALSE;
    /* The next PMShell keeps it. */
    g_outside.fIsShell = TRUE;
    Shell_WantRestart();
    CHECK(Shell_RestartIfWanted());
    CHECK(g_outside.pfnShowInFolder == NULL);
    if (fMade)
        DeleteFileW(szFileManager);
}

/*
 * Reported by a user with NordVPN: its command is the first in the menu of a
 * folder, and Windows took it for a shortcut to one. So Windows is not asked.
 */
static void a_shortcut_to_a_folder_opens_in_file_manager(void)
{
    WCHAR szFileManager[MAX_PATH], szLink[MAX_PATH], szWanted[2 * MAX_PATH];
    BOOL fMade;

    MakeFileManager(szFileManager, &fMade);
    Fixture_Reset();
    lstrcpyW(szLink, Fixture_Path(L"Music.lnk"));
    CHECK(Shortcut_Create(szLink, Fixture_Path(L"user")));
    wnsprintfW(szWanted, ARRAYSIZE(szWanted), L"\\winfile.exe\" /folder \"%s\"", Fixture_Path(L"user"));

    /* Beside Explorer it is for Windows to say. */
    CHECK(Items_Start(NULL, szLink, FALSE));
    CHECK_STR(g_outside.szLaunched, szLink);

    g_outside.fIsShell = TRUE;
    Logon_TakeFolders();
    CHECK(Items_Start(NULL, szLink, FALSE));
    CHECK(StrStrW(g_outside.szStarted, szWanted) != NULL);
    g_outside.szStarted[0] = L'\0';
    CHECK(Items_Start(NULL, Fixture_Path(L"user"), FALSE));
    CHECK(StrStrW(g_outside.szStarted, szWanted) != NULL);
    CHECK_INT(g_outside.cLaunches, 1);

    /* A program, and a folder when Explorer is chosen for them. */
    CHECK(Shortcut_Create(szLink, L"notepad.exe"));
    CHECK(Items_Start(NULL, szLink, FALSE));
    CHECK_INT(g_outside.cLaunches, 2);
    g_settings.fFoldersInExplorer = TRUE;
    Logon_TakeFolders();
    CHECK(Items_Start(NULL, Fixture_Path(L"user"), FALSE));
    CHECK_INT(g_outside.cLaunches, 3);

    g_settings.fFoldersInExplorer = FALSE;
    DeleteFileW(szLink);
    if (fMade)
        DeleteFileW(szFileManager);
}

static void TellOfNewWindow(HWND hwnd)
{
    SendMessageW(g_hwndFrame, RegisterWindowMessageW(L"SHELLHOOK"), HSHELL_WINDOWCREATED, (LPARAM)hwnd);
}

/* "explorer.exe /select," asks nobody. Its window is Explorer's to show if folders are. */
static void a_file_explorer_was_told_to_show_opens_in_file_manager(void)
{
    static const WCHAR c_szFile[] = L"C:\\Down loads\\a, b.zip";
    WNDCLASSW wc;
    WCHAR szFileManager[MAX_PATH];
    BOOL fMade;
    HWND hwnd;

    MakeFileManager(szFileManager, &fMade);
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"CabinetWClass";
    RegisterClassW(&wc);
    hwnd = CreateWindowW(L"CabinetWClass", L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    CHECK(hwnd != NULL);

    TellOfNewWindow(g_hwndFrame);
    CHECK_INT(g_outside.cExplorersRead, 0);
    TellOfNewWindow(hwnd);
    CHECK_INT(g_outside.cExplorersRead, 1);

    CHECK(!SendMessageW(g_hwndFrame, WM_EXPLORERFILE, 0, (LPARAM)c_szFile));        /* from anybody */
    CHECK(ExplorerWin_GiveFile(c_szFile));
    CHECK(StrStrW(g_outside.szStarted, L"\\winfile.exe\" /select \"C:\\Down loads\\a, b.zip\"") != NULL);

    g_settings.fFoldersInExplorer = TRUE;
    TellOfNewWindow(hwnd);
    CHECK(!ExplorerWin_GiveFile(c_szFile));
    g_settings.fFoldersInExplorer = FALSE;
    g_outside.fIsShell = FALSE;
    TellOfNewWindow(hwnd);
    CHECK_INT(g_outside.cExplorersRead, 1);

    DestroyWindow(hwnd);
    UnregisterClassW(L"CabinetWClass", g_hInst);
    if (fMade)
        DeleteFileW(szFileManager);
}

static void folders_open_in_what_is_chosen_on_f3_at_once(void)
{
    WCHAR szFileManager[MAX_PATH];
    BOOL fMade;

    MakeFileManager(szFileManager, &fMade);

    /* Beside Explorer they are Explorer's, whatever is chosen. */
    Fixture_Reset();
    F3AndChooseOpener(1, 0);
    F3AndChooseOpener(0, 0);
    CHECK_STR(g_outside.szFolderOpener, L"");

    SignIn();
    g_outside.fIsShell = TRUE;
    F3AndChooseOpener(1, 0);
    CHECK_STR(g_outside.szFolderOpener, L"");

    /* And so it stays when PMShell is started again. */
    Shell_Arriving();
    CHECK(Logon_SetShell());
    Logon_TakeNames();
    CHECK_STR(g_outside.szFolderOpener, L"");

    F3AndChooseOpener(0, 0);
    CHECK_STR(g_outside.szFolderOpener, szFileManager);

    /* Explorer at the next sign-in, and then PMShell after all. */
    F3AndChooseOpener(0, IDC_LOGON_EXPLORER);
    CHECK_STR(g_outside.szFolderOpener, L"");
    F3AndChooseOpener(0, IDC_LOGON_SHELL);
    CHECK_STR(g_outside.szFolderOpener, szFileManager);

    if (fMade)
        DeleteFileW(szFileManager);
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

static void choosing_it_explains_first(void)
{
    Fixture_Reset();
    F3AndChooseShell();
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(Logon_GetChoice(), LOGON_SHELL);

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
static void a_refused_choice_keeps_the_shortcut(void)
{
    DWORD cb;

    Fixture_Reset();
    CreateDirectoryW(Fixture_Path(L"user\\Startup"), NULL);
    CHECK(Fixture_MakeFile(L"user\\Startup\\PMShell.lnk"));
    cb = SizeOf(Fixture_Path(L"user\\Startup\\PMShell.lnk"));

    g_outside.fShellStays = TRUE;
    CHECK(!Logon_SetChoice(LOGON_EXPLORER));
    CHECK(PathFileExistsW(Fixture_Path(L"user\\Startup\\PMShell.lnk")));
    CHECK_INT(SizeOf(Fixture_Path(L"user\\Startup\\PMShell.lnk")), cb);

    OnNextDialog(ChooseExplorerAndGiveUp);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    g_outside.fShellStays = FALSE;
}

static void the_shell_switch_is_known_with_more_spaces(void)
{
    CHECK(Shell_IsAskedBy(L"C:\\pmshell.exe /shell"));
    CHECK(Shell_IsAskedBy(L"C:\\pmshell.exe  /shell"));
    CHECK(Shell_IsAskedBy(L"\"C:\\Program Files\\pmshell.exe\" /SHELL "));
    CHECK(!Shell_IsAskedBy(L"C:\\pmshell.exe"));
    CHECK(!Shell_IsAskedBy(L"C:\\pmshell.exe /shelly"));
}

/* The volume keys come to the shell alone. */
static void windows_tells_of_the_volume_keys_only_in_place_of_explorer(void)
{
    Fixture_Reset();
    CHECK(!g_outside.fMediaKeysHeard);
    SignIn();
    CHECK(g_outside.fMediaKeysHeard);
}

static void after_a_crash_it_is_known_and_a_second_one_soon_ends_it(void)
{
    WCHAR szLeft[8];

    Fixture_Reset();
    CHECK_INT(Crash_LookBack(), CRASH_NONE);
    CHECK_INT(Crash_Judge(10), CRASH_ONCE);

    /* No process has this number. */
    SetEnvironmentVariableW(L"PMSHELL_CRASHED", L"3");
    CHECK_INT(Crash_LookBack(), CRASH_ONCE);
    CHECK_INT(GetEnvironmentVariableW(L"PMSHELL_CRASHED", szLeft, ARRAYSIZE(szLeft)), 0);
    CHECK_INT(Crash_Judge(10 * 60000), CRASH_ONCE);
    CHECK_INT(Crash_Judge(5000), CRASH_AGAIN);

    SetEnvironmentVariableW(L"PMSHELL_CRASHED", L"+3");
    CHECK_INT(Crash_LookBack(), CRASH_AGAIN);
    CHECK_INT(Crash_LookBack(), CRASH_NONE);
}

void Tests_Shell(void)
{
    Test_Suite("In place of Explorer");

    RUN(it_is_the_shell_from_the_first_time_on_without_a_question);
    RUN(a_pmshell_that_cannot_start_leaves_explorer);
    RUN(what_starts_with_windows_is_started_once);
    RUN(the_startup_programs_are_marked_before_they_start);
    RUN(at_the_sign_in_the_startup_programs_start);
    RUN(what_is_to_run_once_does_and_shift_stops_the_rest);
    RUN(windows_is_asked_once_for_the_sound_of_its_start);
    RUN(the_shells_place_is_taken_before_anything_starts);
    RUN(the_host_of_apps_ends_when_the_last_app_is_closed);
    RUN(the_host_of_apps_stays_while_an_app_is_on_its_way);
    RUN(an_app_another_program_opened_comes_to_the_front);
    RUN(settings_opened_from_a_message_come_to_the_front);
    RUN(settings_that_are_open_already_come_to_the_front_too);
    RUN(an_app_that_comes_much_later_is_left_where_it_is);
    RUN(the_host_of_apps_ends_before_explorer_starts);
    RUN(windows_r_opens_the_run_dialog);
    RUN(there_is_one_run_dialog_at_most);
    RUN(typing_pmshell_starts_the_shell_again);
    RUN(restart_starts_the_same_pmshell_once);
    RUN(a_restart_keeps_what_was_chosen_on_f3_since);
    RUN(folders_open_in_file_manager_only_while_pmshell_is_the_shell);
    RUN(folders_open_in_what_is_chosen_on_f3_at_once);
    RUN(show_in_folder_opens_what_is_chosen_on_f3);
    RUN(a_shortcut_to_a_folder_opens_in_file_manager);
    RUN(a_file_explorer_was_told_to_show_opens_in_file_manager);
    RUN(the_host_of_modern_apps_is_known_by_its_program);
    RUN(alt_f4_on_the_shell_asks_to_exit_windows);
    RUN(choosing_it_explains_first);
    RUN(when_it_is_refused_pmshell_opens_after_logon);
    RUN(a_choice_that_cannot_be_made_changes_nothing);
    RUN(a_refused_choice_keeps_the_shortcut);
    RUN(the_shell_switch_is_known_with_more_spaces);
    RUN(windows_tells_of_the_volume_keys_only_in_place_of_explorer);
    RUN(after_a_crash_it_is_known_and_a_second_one_soon_ends_it);
}
