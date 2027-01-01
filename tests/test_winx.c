/*
 * TEST_WINX.C
 *   The menu on Windows+X.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "apphost.h"
#include "appwatch.h"
#include "hotkeys.h"
#include "search.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"
#include "winx.h"

#define MENU_MS         150
#define MN_GETHMENU     0x01E1

static WCHAR s_szMenu[2048];        /* what the menu had, "|" between two entries and "-" for a line */
static WCHAR s_szChosenFirst[128];  /* the entry that was chosen when it opened */
static const char *s_pszKeys;       /* the letters to press in it; "" is Escape */
static BOOL  s_fCameUp;

/* A shortcut as far as the menu looks into it. */
static void MakeShortcut(const WCHAR *pszRelative, BOOL fAdmin)
{
    BYTE ab[76];
    DWORD cb;
    HANDLE hFile = CreateFileW(Fixture_Path(pszRelative), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

    ZeroMemory(ab, sizeof(ab));
    ab[0] = sizeof(ab);
    ab[21] = fAdmin ? 0x20 : 0;
    WriteFile(hFile, ab, sizeof(ab), &cb, NULL);
    CloseHandle(hFile);
}

static void Begin(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    g_outside.fHasAppHost = TRUE;

    SHCreateDirectoryExW(NULL, Fixture_Path(L"winx\\Group1"), NULL);
    SHCreateDirectoryExW(NULL, Fixture_Path(L"winx\\Group2"), NULL);
    SHCreateDirectoryExW(NULL, Fixture_Path(L"winx\\Group3"), NULL);
    MakeShortcut(L"winx\\Group1\\1 - Desktop.lnk", FALSE);
    MakeShortcut(L"winx\\Group2\\1 - Run.lnk", FALSE);
    MakeShortcut(L"winx\\Group2\\2 - Search.lnk", FALSE);
    MakeShortcut(L"winx\\Group2\\3 - Windows Explorer.lnk", FALSE);
    MakeShortcut(L"winx\\Group2\\4 - Control Panel.lnk", FALSE);
    MakeShortcut(L"winx\\Group2\\5 - Task Manager.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\01 - Command Prompt.lnk", TRUE);
    MakeShortcut(L"winx\\Group3\\01a - Windows PowerShell.lnk", TRUE);
    MakeShortcut(L"winx\\Group3\\02 - Command Prompt.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\02a - Windows PowerShell.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\04 - Disk Management.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\04-1 - NetworkStatus.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\06 - SystemAbout.lnk", FALSE);
    MakeShortcut(L"winx\\Group3\\10 - AppsAndFeatures.lnk", FALSE);
    DeleteFileW(Fixture_Path(L"winx\\wt.exe"));
}

/* The other tests are of a Windows without the menu. */
static void End(void)
{
    static const WCHAR *const c_apsz[] = {
        L"winx\\Group1\\1 - Desktop.lnk", L"winx\\Group2\\1 - Run.lnk", L"winx\\Group2\\2 - Search.lnk",
        L"winx\\Group2\\3 - Windows Explorer.lnk", L"winx\\Group2\\4 - Control Panel.lnk",
        L"winx\\Group2\\5 - Task Manager.lnk", L"winx\\Group3\\01 - Command Prompt.lnk",
        L"winx\\Group3\\01a - Windows PowerShell.lnk", L"winx\\Group3\\02 - Command Prompt.lnk",
        L"winx\\Group3\\02a - Windows PowerShell.lnk", L"winx\\Group3\\04 - Disk Management.lnk",
        L"winx\\Group3\\04-1 - NetworkStatus.lnk", L"winx\\Group3\\06 - SystemAbout.lnk",
        L"winx\\Group3\\10 - AppsAndFeatures.lnk", L"winx\\Group3\\99 - My Tool.lnk", L"winx\\wt.exe"
    };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apsz); i++)
        DeleteFileW(Fixture_Path(c_apsz[i]));
    RemoveDirectoryW(Fixture_Path(L"winx\\Group1"));
    RemoveDirectoryW(Fixture_Path(L"winx\\Group2"));
    RemoveDirectoryW(Fixture_Path(L"winx\\Group3"));
    RemoveDirectoryW(Fixture_Path(L"winx"));
}

static void ReadMenu(HMENU hMenu)
{
    WCHAR szEntry[128];
    int i;

    for (i = 0; i < GetMenuItemCount(hMenu); i++)
    {
        UINT fState = GetMenuState(hMenu, (UINT)i, MF_BYPOSITION);

        if (i > 0)
            Str_Cat(s_szMenu, ARRAYSIZE(s_szMenu), L"|");

        if (!(fState & MF_POPUP) && (fState & MF_SEPARATOR))
        {
            Str_Cat(s_szMenu, ARRAYSIZE(s_szMenu), L"-");
            continue;
        }

        GetMenuStringW(hMenu, (UINT)i, szEntry, ARRAYSIZE(szEntry), MF_BYPOSITION);
        Str_Cat(s_szMenu, ARRAYSIZE(s_szMenu), szEntry);
        if (fState & MF_HILITE)
            Str_Copy(s_szChosenFirst, ARRAYSIZE(s_szChosenFirst), szEntry);

        if (GetSubMenu(hMenu, i) != NULL)
        {
            Str_Cat(s_szMenu, ARRAYSIZE(s_szMenu), L"[");
            ReadMenu(GetSubMenu(hMenu, i));
            Str_Cat(s_szMenu, ARRAYSIZE(s_szMenu), L"]");
        }
    }
}

static void CALLBACK InMenu(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    HWND hwndMenu = FindWindowW(L"#32768", NULL);
    HWND hwndOwner = FindWindowW(L"STATIC", Str_Load(IDS_WINX_NAME));

    (void)uMsg;
    (void)dwTime;

    if (hwndMenu == NULL || hwndOwner == NULL)
    {
        KillTimer(hwnd, idTimer);
        return;
    }

    if (!s_fCameUp)
    {
        s_fCameUp = TRUE;
        ReadMenu((HMENU)SendMessageW(hwndMenu, MN_GETHMENU, 0, 0));
    }

    /* One letter each time, so that a menu inside the menu has opened before the next. */
    if (*s_pszKeys != '\0')
        PostMessageW(hwndOwner, WM_CHAR, (WPARAM)*s_pszKeys++, 0);
    else
        EndMenu();
}

static void Press(const char *pszKeys)
{
    UINT_PTR idTimer;

    s_szMenu[0] = s_szChosenFirst[0] = L'\0';
    s_fCameUp = FALSE;
    s_pszKeys = pszKeys;

    idTimer = SetTimer(NULL, 0, MENU_MS, InMenu);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_WINX, 0);
    KillTimer(NULL, idTimer);
    Pump();

    CHECK(s_fCameUp);
    CHECK(FindWindowW(L"STATIC", Str_Load(IDS_WINX_NAME)) == NULL);
}

static void it_has_the_entries_of_windows_in_their_order(void)
{
    Begin();
    Press("");
    CHECK_STR(s_szMenu,
        L"Installed A&pps|S&ystemAbout|Net&workStatus|Dis&k Management|W&indows PowerShell|Windows PowerShell (&Admin)|-|"
        L"&Task Manager|Setti&ngs|Fil&e Manager|&Search|&Run|-|"
        L"Sh&ut Down or Sign Out[S&ign out|&Sleep|&Hibernate|Sh&ut down|&Restart]|&Desktop");
    CHECK_STR(s_szChosenFirst, L"Installed A&pps");

    /* Left with Escape it has done nothing. */
    CHECK_INT(g_outside.cLaunches + g_outside.cRunDialogs + g_outside.cExits + g_outside.cSwitches, 0);
    CHECK_STR(g_outside.szApp, L"");
    CHECK_STR(Focus(), L"list of Main");
    End();
}

static void what_needs_no_explorer_starts_from_its_shortcut(void)
{
    Begin();
    Press("t");
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\Group2\\5 - Task Manager.lnk"));

    /* The shortcut says itself that it runs as administrator. */
    Press("a");
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\Group3\\01a - Windows PowerShell.lnk"));
    CHECK(g_outside.fAsAdministrator);
    End();
}

static void what_was_explorers_goes_to_pmshell(void)
{
    Begin();
    Press("r");
    CHECK_INT(g_outside.cRunDialogs, 1);

    Press("d");
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);

    Press("e");
    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrIW(g_outside.szStarted, L"winfile") != NULL);
    CHECK(StrStrW(s_szMenu, L"xplorer") == NULL);

    /* Unless Explorer opens the folders. */
    g_settings.fFoldersInExplorer = TRUE;
    Press("e");
    CHECK_STR(g_outside.szLaunched, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}");
    CHECK(StrStrW(s_szMenu, L"xplorer") != NULL);
    g_settings.fFoldersInExplorer = FALSE;

    Press("s");
    CHECK_INT(g_outside.cSwitches, 2);
    CHECK(Search_HasFocus());
    Search_Cancel();
    End();
}

static void settings_open_at_the_page(void)
{
    Begin();
    Press("n");
    CHECK_STR(g_outside.szApp, APP_SETTINGS);
    Press("p");
    CHECK_STR(g_outside.szApp, L"ms-settings:appsfeatures");
    Press("w");
    CHECK_STR(g_outside.szApp, L"ms-settings:network-status");
    g_settings.nNetworkOpens = NETWORKOPENS_CONNECTIONS;
    Press("w");
    CHECK_STR(g_outside.szStarted, L"control.exe ncpa.cpl");
    g_settings.nNetworkOpens = NETWORKOPENS_LIST;
    End();
}

/* Then the Control Panel opens, and the names Windows gives the shortcuts are the right ones. */
static void where_settings_cannot_open_the_names_say_so(void)
{
    Begin();
    g_outside.fHasAppHost = FALSE;
    Press("");
    CHECK(StrStrW(s_szMenu, L"Control &Panel|") != NULL);
    CHECK(StrStrW(s_szMenu, L"Setti&ngs") == NULL);
    CHECK(StrStrW(s_szMenu, L"Installed") == NULL);
    End();
}

static void u_and_u_shut_down(void)
{
    Begin();
    Press("uu");
    CHECK_INT(g_outside.cExits, 1);
    CHECK_INT(g_outside.nExit, EXITWIN_SHUTDOWN);

    Press("ui");
    CHECK_INT(g_outside.nExit, EXITWIN_SIGNOUT);

    /* Windows has updates that wait: two more ways, with letters of their own. */
    g_outside.fUpdatesWait = TRUE;
    Press("up");
    CHECK_INT(g_outside.nExit, EXITWIN_UPDATEOFF);
    Press("ud");
    CHECK_INT(g_outside.nExit, EXITWIN_UPDATERESTART);
    Press("uu");
    CHECK_INT(g_outside.nExit, EXITWIN_SHUTDOWN);
    g_outside.fUpdatesWait = FALSE;

    g_outside.fExitFails = TRUE;
    Press("ur");
    CHECK_INT(g_outside.cMessages, 1);

    g_outside.fNoSleep = TRUE;
    Press("");
    CHECK(StrStrW(s_szMenu, L"[S&ign out|Sh&ut down|&Restart]") != NULL);
    End();
}

static void windows_terminal_comes_before_powershell(void)
{
    Begin();
    Fixture_MakeFile(L"winx\\wt.exe");
    Press("i");
    CHECK(StrStrW(s_szMenu, L"|Term&inal|Terminal (&Admin)|-|") != NULL);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\wt.exe"));
    CHECK(!g_outside.fAsAdministrator);

    Press("a");
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\wt.exe"));
    CHECK(g_outside.fAsAdministrator);
    End();
}

/* Installed, but Windows does not let it run: its licence from the Store is missing. */
static void a_terminal_that_does_not_start_is_replaced_by_powershell(void)
{
    Begin();
    Fixture_MakeFile(L"winx\\wt.exe");
    g_outside.fTryFails = TRUE;
    Press("a");
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\Group3\\01a - Windows PowerShell.lnk"));
    CHECK(g_outside.fAsAdministrator);
    End();
}

/* Windows 8 has nothing else. */
static void without_powershell_there_is_the_command_prompt(void)
{
    Begin();
    DeleteFileW(Fixture_Path(L"winx\\Group3\\01a - Windows PowerShell.lnk"));
    DeleteFileW(Fixture_Path(L"winx\\Group3\\02a - Windows PowerShell.lnk"));
    Press("c");
    CHECK(StrStrW(s_szMenu, L"|&Command Prompt|Command Prompt (&Admin)|-|") != NULL);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"winx\\Group3\\02 - Command Prompt.lnk"));
    End();
}

static void an_entry_of_the_users_own_is_there_too(void)
{
    Begin();
    MakeShortcut(L"winx\\Group3\\99 - My Tool.lnk", FALSE);
    Press("");
    CHECK(StrStrW(s_szMenu, L"My Tool|Installed A&pps|") != NULL);
    End();
}

static void CALLBACK PressAgain(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    (void)uMsg;
    (void)dwTime;
    KillTimer(hwnd, idTimer);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_WINX, 0);
}

static void the_same_key_closes_it(void)
{
    Begin();
    SetTimer(NULL, 0, MENU_MS, PressAgain);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_WINX, 0);
    Pump();
    CHECK(FindWindowW(L"STATIC", Str_Load(IDS_WINX_NAME)) == NULL);
    CHECK_INT(g_outside.cLaunches, 0);
    End();
}

/* An account that has never run Explorer has no folder yet; Windows has one for new accounts. */
static void without_a_folder_of_the_users_the_one_for_new_accounts_is_read(void)
{
    Begin();
    End();
    CHECK(!WinX_IsThere());

    SHCreateDirectoryExW(NULL, Fixture_Path(L"winx-default\\Group1"), NULL);
    MakeShortcut(L"winx-default\\Group1\\1 - Desktop.lnk", FALSE);
    CHECK(WinX_IsThere());
    Press("");
    CHECK(StrStrW(s_szMenu, L"&Desktop") != NULL);

    DeleteFileW(Fixture_Path(L"winx-default\\Group1\\1 - Desktop.lnk"));
    RemoveDirectoryW(Fixture_Path(L"winx-default\\Group1"));
    RemoveDirectoryW(Fixture_Path(L"winx-default"));
}

/* On Windows 7 the key would open an empty menu, so it is not taken there. */
static void the_key_is_taken_only_where_windows_has_the_menu(void)
{
    Begin();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_WINX], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_WINX], 0);
    End();

    CHECK(!WinX_IsThere());
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_WINX], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_RUN], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
}

/* Microsoft's program for apps takes the key as well, and is there first when PMShell is restarted. */
static void the_key_comes_back_when_the_host_of_the_apps_has_gone(void)
{
    Begin();
    g_outside.idKeyHeld = HOTKEY_WINX;
    HotKeys_Take(TRUE);
    AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_WINX], 0);

    g_outside.idKeyHeld = 0;
    AppWatch_OnTimer(IDT_APPWATCH);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_WINX], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
    End();
}

void Tests_WinX(void)
{
    RUN(it_has_the_entries_of_windows_in_their_order);
    RUN(what_needs_no_explorer_starts_from_its_shortcut);
    RUN(what_was_explorers_goes_to_pmshell);
    RUN(settings_open_at_the_page);
    RUN(where_settings_cannot_open_the_names_say_so);
    RUN(u_and_u_shut_down);
    RUN(windows_terminal_comes_before_powershell);
    RUN(a_terminal_that_does_not_start_is_replaced_by_powershell);
    RUN(without_powershell_there_is_the_command_prompt);
    RUN(an_entry_of_the_users_own_is_there_too);
    RUN(the_same_key_closes_it);
    RUN(without_a_folder_of_the_users_the_one_for_new_accounts_is_read);
    RUN(the_key_is_taken_only_where_windows_has_the_menu);
    RUN(the_key_comes_back_when_the_host_of_the_apps_has_gone);
}
