/*
 * TEST_EXITWIN.C
 *   The Exit Windows dialog, and the way to File Manager. Nothing here
 *   can end the session: the tests' stand-in only notes what was asked.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "exitwin.h"
#include "fixture.h"
#include "sysint.h"
#include "settings.h"

static void AskToExitWindows(void)
{
    PostMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_EXITWINDOWS, 0);
    Pump();
}

/* What the File menu holds when the user opens the menus. */
static BOOL MenuHasExitWindows(void)
{
    SendMessageW(g_hwndFrame, WM_INITMENU, (WPARAM)GetMenu(g_hwndFrame), 0);
    return GetMenuState(GetMenu(g_hwndFrame), IDM_FILE_EXITWINDOWS, MF_BYCOMMAND) != (UINT)-1;
}

static void exit_windows_is_on_the_menu_only_for_the_shell(void)
{
    WCHAR szText[64];

    Fixture_Reset();
    CHECK(!MenuHasExitWindows());

    g_outside.fIsShell = TRUE;
    CHECK(MenuHasExitWindows());
    CHECK(MenuHasExitWindows());
    GetMenuStringW(GetMenu(g_hwndFrame), IDM_FILE_EXITWINDOWS, szText, ARRAYSIZE(szText), MF_BYCOMMAND);
    CHECK_STR(szText, L"E&xit Windows...\tAlt+F4");
    CHECK(GetMenuState(GetMenu(g_hwndFrame), IDM_FILE_EXIT, MF_BYCOMMAND) == (UINT)-1);

    /* Once, and gone again when Explorer is back. */
    g_outside.fIsShell = FALSE;
    CHECK(!MenuHasExitWindows());
    CHECK(GetMenuState(GetMenu(g_hwndFrame), IDM_FILE_EXIT, MF_BYCOMMAND) != (UINT)-1);
}

static WCHAR s_szFirst[64];
static int   s_cChoices;
static BOOL  s_fListHasFocus;

static void LookAndCancel(HWND hwndDlg)
{
    lstrcpynW(s_szFirst, Dialog_SelectedEntry(hwndDlg, IDC_EXITCHOICES), ARRAYSIZE(s_szFirst));
    s_cChoices = Dialog_EntryCount(hwndDlg, IDC_EXITCHOICES);
    s_fListHasFocus = (GetFocus() == GetDlgItem(hwndDlg, IDC_EXITCHOICES));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void ChooseRestart(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_EXITCHOICES, L"Restart"));
    Dialog_Press(hwndDlg, IDOK);
}

static void ChooseSignOut(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_EXITCHOICES, L"Sign out"));
    Dialog_Press(hwndDlg, IDOK);
}

static void exit_windows_starts_on_a_choice_and_cancel_does_nothing(void)
{
    Fixture_Reset();
    OnNextDialog(LookAndCancel);
    AskToExitWindows();

    CHECK(DialogCameUp());
    CHECK_STR(s_szFirst, L"Shut down");
    CHECK_INT(s_cChoices, 6);
    CHECK(s_fListHasFocus);
    CHECK_INT(g_outside.cExits, 0);
    CHECK_STR(Focus(), L"list of Main");
}

static void exit_windows_does_what_was_chosen_once(void)
{
    Fixture_Reset();
    OnNextDialog(ChooseRestart);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cExits, 1);
    CHECK_INT(g_outside.nExit, EXITWIN_RESTART);

    OnNextDialog(ChooseSignOut);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cExits, 2);
    CHECK_INT(g_outside.nExit, EXITWIN_SIGNOUT);
    CHECK_INT(g_outside.cMessages, 0);
}

static void what_the_computer_cannot_do_is_not_offered(void)
{
    Fixture_Reset();
    g_outside.fNoSleep = TRUE;
    OnNextDialog(LookAndCancel);
    AskToExitWindows();

    CHECK(DialogCameUp());
    CHECK_INT(s_cChoices, 4);

    g_outside.fNoLock = TRUE;
    OnNextDialog(LookAndCancel);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(s_cChoices, 3);
}

static void ChooseUpdate(HWND hwndDlg)
{
    lstrcpynW(s_szFirst, Dialog_SelectedEntry(hwndDlg, IDC_EXITCHOICES), ARRAYSIZE(s_szFirst));
    s_cChoices = Dialog_EntryCount(hwndDlg, IDC_EXITCHOICES);
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_EXITCHOICES, L"Update and shut down"));
    Dialog_Press(hwndDlg, IDOK);
}

/* Two more choices, but not the first one: Alt+F4 and Enter is a shut down as it always was. */
static void updates_that_wait_can_be_installed_on_the_way_out(void)
{
    Fixture_Reset();
    g_outside.fUpdatesWait = TRUE;
    OnNextDialog(ChooseUpdate);
    AskToExitWindows();

    CHECK(DialogCameUp());
    CHECK_STR(s_szFirst, L"Shut down");
    CHECK_INT(s_cChoices, 8);
    CHECK_INT(g_outside.cExits, 1);
    CHECK_INT(g_outside.nExit, EXITWIN_UPDATEOFF);
}

static int s_cButtons;

/* As the keyboard does it, through the dialog. */
static void KeyIn(HWND hwndDlg, UINT uMsg, WPARAM wKey)
{
    MSG msg;

    ZeroMemory(&msg, sizeof(msg));
    msg.hwnd = GetFocus();
    msg.message = uMsg;
    msg.wParam = wKey;
    msg.lParam = 1;
    IsDialogMessageW(hwndDlg, &msg);
}

static void CheckOn(const WCHAR *pszButton)
{
    WCHAR szName[64] = L"";

    GetWindowTextW(GetFocus(), szName, ARRAYSIZE(szName));
    CHECK_STR(szName, pszButton);
}

/* Enter presses the one with the keyboard. */
static void EnterOnSignOut(HWND hwndDlg)
{
    WCHAR szTitle[64] = L"";

    GetWindowTextW(hwndDlg, szTitle, ARRAYSIZE(szTitle));
    CHECK_STR(szTitle, L"Exit Windows");
    CheckOn(L"Sh&ut down");
    KeyIn(hwndDlg, WM_KEYDOWN, VK_RIGHT);
    CheckOn(L"&Restart");
    KeyIn(hwndDlg, WM_KEYDOWN, VK_TAB);
    CheckOn(L"S&ign out");
    CHECK_INT(g_outside.cExits, 0);
    KeyIn(hwndDlg, WM_KEYDOWN, VK_RETURN);
}

/* As in Windows XP: Down and Right go on and Up and Left go back, in the order of Tab, Cancel is the last, and that is all. */
static void GoAllTheWay(HWND hwndDlg)
{
    static const WPARAM c_awNext[] = { VK_DOWN, VK_RIGHT }, c_awBack[] = { VK_UP, VK_LEFT };
    int i, k, c = 0;

    while (GetDlgItem(hwndDlg, IDC_EXITBUTTON + c) != NULL)
        c++;
    for (k = 0; k < 2; k++)
    {
        for (i = 0; i < c; i++)
        {
            CHECK_INT(GetDlgCtrlID(GetFocus()), IDC_EXITBUTTON + i);
            KeyIn(hwndDlg, WM_KEYDOWN, c_awNext[k]);
        }
        CHECK_INT(GetDlgCtrlID(GetFocus()), IDCANCEL);
        KeyIn(hwndDlg, WM_KEYDOWN, c_awNext[k]);
        CHECK_INT(GetDlgCtrlID(GetFocus()), IDCANCEL);
        for (i = c - 1; i >= 0; i--)
        {
            KeyIn(hwndDlg, WM_KEYDOWN, c_awBack[k]);
            CHECK_INT(GetDlgCtrlID(GetFocus()), IDC_EXITBUTTON + i);
        }
        KeyIn(hwndDlg, WM_KEYDOWN, c_awBack[k]);
        CHECK_INT(GetDlgCtrlID(GetFocus()), IDC_EXITBUTTON);
    }
    s_cButtons = c;

    /* Enter on Cancel does nothing but close it. */
    for (i = 0; i < c; i++)
        KeyIn(hwndDlg, WM_KEYDOWN, VK_DOWN);
    KeyIn(hwndDlg, WM_KEYDOWN, VK_RETURN);
}

static void arrows_go_from_button_to_button_and_to_cancel(void)
{
    static const struct { BOOL fNoLock, fNoSleep, fUpdatesWait; int cButtons; } c_a[] = {
        { FALSE, FALSE, FALSE, 6 }, { TRUE, FALSE, FALSE, 5 }, { FALSE, TRUE, FALSE, 4 }, { TRUE, TRUE, FALSE, 3 },
        { FALSE, FALSE, TRUE, 8 }, { TRUE, FALSE, TRUE, 7 }
    };
    UINT i;

    Fixture_Reset();
    g_settings.nExitLook = EXITLOOK_BUTTONS;
    for (i = 0; i < ARRAYSIZE(c_a); i++)
    {
        g_outside.fNoLock = c_a[i].fNoLock;
        g_outside.fNoSleep = c_a[i].fNoSleep;
        g_outside.fUpdatesWait = c_a[i].fUpdatesWait;
        OnNextDialog(GoAllTheWay);
        AskToExitWindows();
        CHECK(DialogCameUp());
        CHECK_INT(s_cButtons, c_a[i].cButtons);
    }
    CHECK_INT(g_outside.cExits, 0);
}

static BOOL s_fStayed;

/* Alt+Tab: first to another window of PMShell, such as its own list of windows, and then to another program. */
static void GoElsewhere(HWND hwndDlg)
{
    SendMessageW(hwndDlg, WM_ACTIVATEAPP, FALSE, 0);
    Pump();
    s_fStayed = IsWindow(hwndDlg) && IsWindowVisible(hwndDlg);

    g_outside.fBehind = TRUE;
    SendMessageW(hwndDlg, WM_ACTIVATEAPP, FALSE, 0);
}

static void going_to_another_program_closes_exit_windows(void)
{
    int nLook;

    for (nLook = EXITLOOK_LIST; nLook < EXITLOOK_COUNT; nLook++)
    {
        Fixture_Reset();
        g_settings.nExitLook = nLook;
        OnNextDialog(GoElsewhere);
        AskToExitWindows();
        CHECK(DialogCameUp());
        CHECK(s_fStayed);
        CHECK_INT(g_outside.cExits, 0);
        CHECK_INT(g_outside.cSwitches, 0);      /* and PMShell does not come to the front again */
    }
}

static void LetterH(HWND hwndDlg)
{
    KeyIn(hwndDlg, WM_CHAR, 'h');
}

/* To ask once more while it is open changes nothing. */
static void CountAndEscape(HWND hwndDlg)
{
    ExitWin_Ask(g_hwndFrame);
    for (s_cButtons = 0; GetDlgItem(hwndDlg, IDC_EXITBUTTON + s_cButtons) != NULL; s_cButtons++)
        ;
    KeyIn(hwndDlg, WM_KEYDOWN, VK_ESCAPE);
}

static void exit_windows_with_buttons_is_done_in_one_press(void)
{
    Fixture_Reset();
    g_settings.nExitLook = EXITLOOK_BUTTONS;

    OnNextDialog(EnterOnSignOut);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cExits, 1);
    CHECK_INT(g_outside.nExit, EXITWIN_SIGNOUT);

    OnNextDialog(LetterH);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cExits, 2);
    CHECK_INT(g_outside.nExit, EXITWIN_HIBERNATE);

    /* Only what the computer can do has a button, and Escape does nothing. */
    g_outside.fNoSleep = TRUE;
    OnNextDialog(CountAndEscape);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(s_cButtons, 4);

    g_outside.fUpdatesWait = TRUE;
    OnNextDialog(CountAndEscape);
    AskToExitWindows();
    CHECK(DialogCameUp());
    CHECK_INT(s_cButtons, 6);
    CHECK_INT(g_outside.cExits, 2);
    CHECK_STR(Focus(), L"list of Main");
}

static void a_refusal_is_told(void)
{
    Fixture_Reset();
    g_outside.fExitFails = TRUE;
    OnNextDialog(ChooseRestart);
    AskToExitWindows();

    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cExits, 1);
    CHECK_INT(g_outside.cMessages, 1);
}

static void ctrl_e_opens_file_manager_beside_pmshell(void)
{
    WCHAR szFolder[MAX_PATH];

    Fixture_Reset();
    Key('E', WITH_CTRL);

    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"winfile.exe");
    CHECK(!g_outside.fAsAdministrator);

    GetModuleFileNameW(NULL, szFolder, ARRAYSIZE(szFolder));
    PathRemoveFileSpecW(szFolder);
    CHECK(StrCmpNIW(g_outside.szLaunched, szFolder, lstrlenW(szFolder)) == 0);
}

void Tests_ExitWin(void)
{
    Test_Suite("Exit Windows and File Manager");

    RUN(exit_windows_is_on_the_menu_only_for_the_shell);
    RUN(exit_windows_starts_on_a_choice_and_cancel_does_nothing);
    RUN(exit_windows_does_what_was_chosen_once);
    RUN(what_the_computer_cannot_do_is_not_offered);
    RUN(updates_that_wait_can_be_installed_on_the_way_out);
    RUN(exit_windows_with_buttons_is_done_in_one_press);
    RUN(arrows_go_from_button_to_button_and_to_cancel);
    RUN(going_to_another_program_closes_exit_windows);
    RUN(a_refusal_is_told);
    RUN(ctrl_e_opens_file_manager_beside_pmshell);
}
