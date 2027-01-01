/*
 * TEST_SWITCHER.C
 *   Alt+Tab and the other keys PMShell answers in every program when it
 *   is the shell. The keys arrive as Windows would report them; the
 *   other programs are plain windows of our own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "attention.h"
#include "arrange.h"
#include "hotkeys.h"
#include "settings.h"
#include "logon.h"

static HWND s_hwndAlpha, s_hwndBeta;

static HWND OpenWindow(const WCHAR *pszTitle, DWORD dwExStyle)
{
    return CreateWindowExW(dwExStyle, L"STATIC", pszTitle, WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0, 0, 100, 100, NULL, NULL, NULL, NULL);
}

/* PMShell in front, then Beta, then Alpha; Alt is held. */
static void OpenPrograms(void)
{
    Fixture_Reset();
    s_hwndAlpha = OpenWindow(L"Alpha", 0);
    s_hwndBeta = OpenWindow(L"Beta", 0);
    SetActiveWindow(g_hwndFrame);
    Pump();
    g_outside.fAltDown = TRUE;
}

static HWND List(void)
{
    HWND hwnd = FindWindowW(L"PMShellSwitcher", NULL);

    return hwnd ? FindWindowExW(hwnd, NULL, L"TaskSwitcherWnd", NULL) : NULL;
}

static void ClosePrograms(void)
{
    /* One left open would take the keys of the next test. */
    CHECK(List() == NULL);
    DestroyWindow(s_hwndAlpha);
    DestroyWindow(s_hwndBeta);
    Pump();
}

static void Press(int idHotKey)
{
    SendMessageW(g_hwndFrame, WM_HOTKEY, (WPARAM)idHotKey, 0);
    Pump();
}

static const WCHAR *Selected(void)
{
    static WCHAR s_szText[256];
    HWND hwndList = List();

    s_szText[0] = L'\0';
    if (hwndList != NULL)
    {
        LVITEMW lvi;

        ZeroMemory(&lvi, sizeof(lvi));
        lvi.pszText = s_szText;
        lvi.cchTextMax = ARRAYSIZE(s_szText);
        SendMessageW(hwndList, LVM_GETITEMTEXTW,
            (WPARAM)ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED), (LPARAM)&lvi);
    }
    return s_szText;
}

/* Holds Alt long enough for the list to show. */
static void Hold(void)
{
    Sleep(130);
    Pump();
}

/* What happens to the list when Alt is let go. */
static void LetAltGo(void)
{
    HWND hwnd = GetFocus();

    g_outside.fAltDown = FALSE;
    PostMessageW(hwnd, WM_SYSKEYUP, VK_MENU, (LPARAM)0xC0380001);
    Pump();
}

static void alt_tab_opens_a_list_on_the_window_before(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK(IsWindowVisible(List()));
    CHECK(GetFocus() == List());
    CHECK_STR(AccessibleName(List()), L"Open windows");
    CHECK_STR(Selected(), L"Beta");
    CHECK_INT(ListView_GetItemCount(List()), 3);
    LetAltGo();
    ClosePrograms();
}

/* Found by ear: "2 of 4" with three windows open. The list's own header was counted. */
static void a_screen_reader_counts_the_windows_and_nothing_else(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 3);
    CHECK_INT(AccessibleChildCount(List()), 3);
    LetAltGo();
    ClosePrograms();
}

static void no_window_comes_to_the_front_until_alt_is_let_go(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCH);
    Press(HOTKEY_SWITCH);
    CHECK_STR(Selected(), L"Alpha");
    CHECK_INT(g_outside.cSwitches, 0);
    CHECK(GetFocus() == List());

    LetAltGo();
    CHECK(List() == NULL);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == s_hwndAlpha);
    ClosePrograms();
}

static void it_goes_round_both_ways(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCHBACK);
    Hold();
    CHECK_STR(Selected(), L"Alpha");
    Press(HOTKEY_SWITCH);
    CHECK_STR(Selected(), L"PMShell");
    Press(HOTKEY_SWITCHBACK);
    CHECK_STR(Selected(), L"Alpha");

    Key(VK_UP, WITH_ALT);
    CHECK_STR(Selected(), L"Beta");
    Key(VK_DOWN, WITH_ALT);
    CHECK_STR(Selected(), L"Alpha");
    Key(VK_HOME, WITH_ALT);
    CHECK_STR(Selected(), L"PMShell");
    Key(VK_END, WITH_ALT);
    CHECK_STR(Selected(), L"Alpha");
    LetAltGo();
    ClosePrograms();
}

static void a_quick_tap_goes_to_the_window_before_without_a_list(void)
{
    OpenPrograms();
    g_outside.fAltDown = FALSE;
    Press(HOTKEY_SWITCH);
    CHECK(List() == NULL);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == s_hwndBeta);

    /* Let go just after: the list was made, but nobody got to hear of it. */
    g_outside.fAltDown = TRUE;
    Press(HOTKEY_SWITCH);
    CHECK(!IsWindowVisible(List()));
    CHECK(GetFocus() != List());
    g_outside.fAltDown = FALSE;
    Hold();
    CHECK(List() == NULL);
    CHECK_INT(g_outside.cSwitches, 2);
    ClosePrograms();
}

static void escape_leaves_you_where_you_were(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCH);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCHCANCEL], MOD_ALT);
    Press(HOTKEY_SWITCHCANCEL);
    CHECK(List() == NULL);
    CHECK(g_outside.hwndSwitchedTo != s_hwndAlpha && g_outside.hwndSwitchedTo != s_hwndBeta);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCHCANCEL], 0);
    ClosePrograms();
}

static void with_ctrl_the_list_waits_for_enter(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCHSTAY);
    LetAltGo();
    CHECK(List() != NULL);
    Key(VK_TAB, 0);
    CHECK_STR(Selected(), L"Alpha");
    Key(VK_RETURN, 0);
    CHECK(List() == NULL);
    CHECK(g_outside.hwndSwitchedTo == s_hwndAlpha);
    CHECK_INT(g_outside.cLaunches, 0);
    ClosePrograms();
}

static void the_list_cascades_and_tiles_the_windows(void)
{
    OpenPrograms();
    Press(HOTKEY_TASKLIST);
    CHECK(List() != NULL);
    Key(VK_F5, WITH_SHIFT);
    CHECK_INT(g_outside.nArranged, ARRANGE_CASCADE);
    CHECK_INT(g_outside.cArranged, 3);
    CHECK(List() == NULL);

    Press(HOTKEY_TASKLIST);
    Key(VK_F4, WITH_SHIFT);
    CHECK_INT(g_outside.nArranged, ARRANGE_TILE);
    ClosePrograms();
}

static void what_is_no_program_is_not_listed(void)
{
    HWND hwndTool, hwndNoName, hwndDialog;

    OpenPrograms();
    hwndTool = OpenWindow(L"Tool", WS_EX_TOOLWINDOW);
    hwndNoName = OpenWindow(L"", 0);
    hwndDialog = CreateWindowExW(0, L"STATIC", L"Dialog", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, s_hwndAlpha, NULL, NULL, NULL);
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 3);
    LetAltGo();
    DestroyWindow(hwndDialog);
    DestroyWindow(hwndNoName);
    DestroyWindow(hwndTool);
    ClosePrograms();
}

static void windows_e_opens_file_manager(void)
{
    Fixture_Reset();
    Press(HOTKEY_FILEMANAGER);
    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrW(g_outside.szStarted, L"\\winfile.exe\" /drives") != NULL);
    CHECK_INT(g_outside.cLaunches, 0);

    /* One that does not start is asked for in the way that tells the user. */
    g_outside.fStartFails = TRUE;
    Press(HOTKEY_FILEMANAGER);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"winfile.exe");
}

/* Not everybody wants the drives. */
static void windows_e_starts_where_it_was_chosen(void)
{
    WCHAR szFolder[MAX_PATH + 16];

    Fixture_Reset();
    g_settings.nFileManagerStart = FILEMAN_LAST;
    Press(HOTKEY_FILEMANAGER);
    CHECK_STR(PathFindFileNameW(g_outside.szStarted), L"winfile.exe\"");

    g_settings.nFileManagerStart = FILEMAN_USERFOLDER;
    Press(HOTKEY_FILEMANAGER);
    lstrcpyW(szFolder, L"\" /start \"");
    SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder + lstrlenW(szFolder));
    lstrcatW(szFolder, L"\"");
    CHECK(StrStrW(g_outside.szStarted, szFolder) != NULL);

    g_settings.nFileManagerStart = FILEMAN_FOLDER;
    lstrcpyW(g_settings.szStartFolder, L"D:\\My Music");
    Press(HOTKEY_FILEMANAGER);
    CHECK(StrStrW(g_outside.szStarted, L"\\winfile.exe\" /start \"D:\\My Music\"") != NULL);

    /* Ctrl+E is always the folder of last time. */
    Key('E', WITH_CTRL);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"winfile.exe");
    g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.szStartFolder[0] = L'\0';
}

/* With Explorer chosen on F3, Windows+E still went to File Manager. */
static void windows_e_opens_explorer_if_that_opens_folders(void)
{
    WCHAR szFolder[MAX_PATH];

    Fixture_Reset();
    g_settings.fFoldersInExplorer = TRUE;
    g_settings.nExplorerStart = EXPLORER_THISPC;
    Press(HOTKEY_FILEMANAGER);
    CHECK_STR(g_outside.szLaunched, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}");

    g_settings.nExplorerStart = EXPLORER_USERFOLDER;
    Press(HOTKEY_FILEMANAGER);
    SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder);
    CHECK_STR(g_outside.szLaunched, szFolder);

    g_settings.nExplorerStart = EXPLORER_FOLDER;
    lstrcpynW(g_settings.szStartFolder, Fixture_Path(L"user\\Games"), MAX_PATH);
    Press(HOTKEY_FILEMANAGER);
    CHECK_STR(g_outside.szLaunched, g_settings.szStartFolder);

    /* One on a drive that is away. */
    lstrcpyW(g_settings.szStartFolder, L"X:\\away");
    Press(HOTKEY_FILEMANAGER);
    CHECK_STR(g_outside.szLaunched, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}");
    g_settings.szStartFolder[0] = L'\0';

    /* Ctrl+E has File Manager's name on the menu. */
    Key('E', WITH_CTRL);
    CHECK_STR(PathFindFileNameW(g_outside.szLaunched), L"winfile.exe");
    g_settings.fFoldersInExplorer = FALSE;
    g_settings.nExplorerStart = EXPLORER_THISPC;
}

static void the_keys_are_taken_and_given_back(void)
{
    Fixture_Reset();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_RUN], MOD_WIN | MOD_NOREPEAT);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_FILEMANAGER], MOD_WIN | MOD_NOREPEAT);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCH], MOD_ALT);
    HotKeys_Take(FALSE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_RUN], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCH], 0);
}

/* Before Windows 11 24H2 the list is part of Windows, and a good one. */
static void a_list_that_windows_has_itself_is_left_alone(void)
{
    Fixture_Reset();
    g_outside.fHasSwitcher = TRUE;
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCH], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCHBACK], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCHSTAY], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_RUN], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
}

/* Wished for by a user who has keys for PMShell and does not want to pass it on the way. */
static void pmshell_can_be_left_out_of_alt_tab(void)
{
    OpenPrograms();
    g_outside.fIsShell = TRUE;
    g_outside.fHasSwitcher = TRUE;
    g_settings.nAltTab = ALTTAB_WITHOUT;

    /* Windows' own list would show it, so the keys are ours at once. */
    HotKeys_UpdateSwitcher();
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCH], MOD_ALT);

    /* From PMShell to the window used last, and with Shift to the one used longest ago. */
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 2);
    CHECK_STR(Selected(), L"Beta");
    Press(HOTKEY_SWITCHCANCEL);
    Press(HOTKEY_SWITCHBACK);
    Hold();
    CHECK_STR(Selected(), L"Alpha");
    Press(HOTKEY_SWITCHCANCEL);

    /* From another window to the one before it. */
    SetActiveWindow(s_hwndBeta);
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_STR(Selected(), L"Alpha");
    Press(HOTKEY_SWITCHCANCEL);
    ClosePrograms();

    /* Alone it stays: the key must do something. */
    Press(HOTKEY_TASKS);
    CHECK_INT(ListView_GetItemCount(List()), 1);
    Press(HOTKEY_SWITCHCANCEL);

    g_settings.nAltTab = ALTTAB_WINDOWS;
    HotKeys_UpdateSwitcher();
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SWITCH], 0);
}

/* Its owner is not in the list, so nothing else would lead there. */
static void a_dialog_of_a_window_that_is_not_listed_is(void)
{
    HWND hwndNoName, hwndDialog;

    OpenPrograms();
    hwndNoName = OpenWindow(L"", 0);
    hwndDialog = CreateWindowExW(0, L"STATIC", L"Dialog", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, hwndNoName, NULL, NULL, NULL);
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 4);
    LetAltGo();
    DestroyWindow(hwndDialog);
    DestroyWindow(hwndNoName);
    ClosePrograms();
}

static void a_window_that_closed_meanwhile_leaves_you_where_you_were(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCHSTAY);
    CHECK_STR(Selected(), L"Beta");
    DestroyWindow(s_hwndBeta);
    Key(VK_RETURN, 0);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);
    ClosePrograms();
}

/* The box a program's own dialog has opened is still that program's. */
static void a_dialog_of_a_dialog_is_not_listed(void)
{
    HWND hwndDialog, hwndBox;

    OpenPrograms();
    hwndDialog = CreateWindowExW(0, L"STATIC", L"Dialog", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, s_hwndAlpha, NULL, NULL, NULL);
    hwndBox = CreateWindowExW(0, L"STATIC", L"Box", WS_POPUP | WS_VISIBLE, 0, 0, 9, 9, hwndDialog, NULL, NULL, NULL);
    Press(HOTKEY_SWITCH);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 3);
    LetAltGo();
    DestroyWindow(hwndBox);
    DestroyWindow(hwndDialog);
    ClosePrograms();
}

static void delete_closes_a_window_and_stays_in_the_list(void)
{
    OpenPrograms();
    Press(HOTKEY_SWITCHSTAY);
    Hold();
    CHECK_STR(Selected(), L"Beta");

    /* It asks first: nothing has changed yet. */
    g_outside.fClosesNot = TRUE;
    Key(VK_DELETE, 0);
    Hold();
    CHECK(g_outside.hwndClosed == s_hwndBeta);
    CHECK_STR(Selected(), L"Beta");
    CHECK_INT(ListView_GetItemCount(List()), 3);

    /* Held down it does nothing more. */
    g_outside.fClosesNot = FALSE;
    SendMessageW(List(), WM_KEYDOWN, VK_DELETE, 0x40000001);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 3);

    Key(VK_DELETE, 0);
    Hold();
    CHECK_STR(Selected(), L"Alpha");
    CHECK_INT(ListView_GetItemCount(List()), 2);

    /* The last of the list gives its place to the one before. */
    Key(VK_DELETE, 0);
    Hold();
    CHECK_INT(ListView_GetItemCount(List()), 1);
    CHECK_STR(Selected(), L"PMShell");
    Key(VK_ESCAPE, 0);
    ClosePrograms();
}

static void ShellHook(UINT uCode, HWND hwnd)
{
    SendMessageW(g_hwndFrame, RegisterWindowMessageW(L"SHELLHOOK"), uCode, (LPARAM)hwnd);
}

static void a_window_that_wants_attention_is_told(void)
{
    WCHAR szLong[200], szName[100];
    UINT i;

    OpenPrograms();
    ShellHook(0x8006, s_hwndBeta);
    Press(HOTKEY_SWITCHSTAY);
    Hold();
    CHECK_STR(Selected(), L"Beta, wants attention");

    /* A title as long as some web pages have does not push the news out. */
    for (i = 0; i < ARRAYSIZE(szLong) - 1; i++)
        szLong[i] = L'x';
    szLong[i] = L'\0';
    SetWindowTextW(s_hwndBeta, szLong);
    Attention_GetName(s_hwndBeta, szName, ARRAYSIZE(szName));
    CHECK_INT(lstrlenW(szName), ARRAYSIZE(szName) - 1);
    CHECK_STR(szName + lstrlenW(szName) - 17, L", wants attention");
    SetWindowTextW(s_hwndBeta, L"Beta");
    Key(VK_ESCAPE, 0);

    ShellHook(4, s_hwndBeta);
    Press(HOTKEY_SWITCHSTAY);
    Hold();
    CHECK_STR(Selected(), L"Beta");
    Key(VK_ESCAPE, 0);
    ClosePrograms();
}

void Tests_Switcher(void)
{
    Test_Suite("Keys in every program");

    RUN(alt_tab_opens_a_list_on_the_window_before);
    RUN(a_screen_reader_counts_the_windows_and_nothing_else);
    RUN(no_window_comes_to_the_front_until_alt_is_let_go);
    RUN(it_goes_round_both_ways);
    RUN(a_quick_tap_goes_to_the_window_before_without_a_list);
    RUN(escape_leaves_you_where_you_were);
    RUN(with_ctrl_the_list_waits_for_enter);
    RUN(the_list_cascades_and_tiles_the_windows);
    RUN(what_is_no_program_is_not_listed);
    RUN(windows_e_opens_file_manager);
    RUN(windows_e_starts_where_it_was_chosen);
    RUN(windows_e_opens_explorer_if_that_opens_folders);
    RUN(the_keys_are_taken_and_given_back);
    RUN(a_list_that_windows_has_itself_is_left_alone);
    RUN(pmshell_can_be_left_out_of_alt_tab);
    RUN(a_dialog_of_a_window_that_is_not_listed_is);
    RUN(a_window_that_closed_meanwhile_leaves_you_where_you_were);
    RUN(a_dialog_of_a_dialog_is_not_listed);
    RUN(delete_closes_a_window_and_stays_in_the_list);
    RUN(a_window_that_wants_attention_is_told);
}
