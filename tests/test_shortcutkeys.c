/*
 * TEST_SHORTCUTKEYS.C
 *   The keys that shortcuts have of their own, and what else Explorer
 *   would have answered.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "hotkeys.h"
#include "search.h"
#include "shortcut.h"
#include "shortcutkeys.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

#define CTRL_ALT_N  ((UINT)MAKELONG('N', MOD_CONTROL | MOD_ALT | MOD_NOREPEAT))

/* A shortcut with a key, as far as it is looked into. */
static void MakeShortcut(const WCHAR *pszRelative, BYTE vkKey, BYTE fHeld)
{
    BYTE ab[76];
    DWORD cb;
    HANDLE hFile = CreateFileW(Fixture_Path(pszRelative), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

    ZeroMemory(ab, sizeof(ab));
    ab[0] = sizeof(ab);
    ab[64] = vkKey;
    ab[65] = fHeld;
    WriteFile(hFile, ab, sizeof(ab), &cb, NULL);
    CloseHandle(hFile);
}

/* The files are read on a thread. */
static BOOL WaitFor(UINT uKey)
{
    int i;

    for (i = 0; i < 400 && g_outside.afShortcutKeys[0] != uKey; i++)
    {
        Pump();
        Sleep(5);
    }
    return g_outside.afShortcutKeys[0] == uKey;
}

static void Reread(void)
{
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_REFRESH, 0);
}

static void End(void)
{
    ShortcutKeys_Take(FALSE);
    DeleteFileW(Fixture_Path(L"user\\Games\\Page.url"));
    Fixture_Reset();
}

static void the_key_of_a_shortcut_is_read_from_its_file(void)
{
    UINT fModifiers, vkKey;

    Fixture_Reset();
    MakeShortcut(L"user\\Notepad.lnk", 'N', HOTKEYF_CONTROL | HOTKEYF_ALT);
    CHECK(Shortcut_GetKey(Fixture_Path(L"user\\Notepad.lnk"), &fModifiers, &vkKey));
    CHECK_INT(vkKey, 'N');
    CHECK_INT(fModifiers, MOD_CONTROL | MOD_ALT);

    MakeShortcut(L"user\\Notepad.lnk", VK_F9, 0);
    CHECK(Shortcut_GetKey(Fixture_Path(L"user\\Notepad.lnk"), &fModifiers, &vkKey));
    CHECK_INT(fModifiers, 0);

    /* None, a letter by itself, a file that is no shortcut, and none at all. */
    MakeShortcut(L"user\\Notepad.lnk", 0, 0);
    CHECK(!Shortcut_GetKey(Fixture_Path(L"user\\Notepad.lnk"), &fModifiers, &vkKey));
    MakeShortcut(L"user\\Notepad.lnk", 'N', HOTKEYF_SHIFT);
    CHECK(!Shortcut_GetKey(Fixture_Path(L"user\\Notepad.lnk"), &fModifiers, &vkKey));
    CHECK(!Shortcut_GetKey(Fixture_Path(L"user\\Paint.lnk"), &fModifiers, &vkKey));
    CHECK(!Shortcut_GetKey(Fixture_Path(L"user\\Nothing.lnk"), &fModifiers, &vkKey));
    End();
}

static void a_page_can_have_a_key_too(void)
{
    UINT fModifiers, vkKey;
    WCHAR szFile[MAX_PATH];

    Fixture_Reset();
    Str_Copy(szFile, ARRAYSIZE(szFile), Fixture_Path(L"user\\Games\\Page.url"));
    WritePrivateProfileStringW(L"InternetShortcut", L"URL", L"https://example.com/", szFile);
    WritePrivateProfileStringW(L"InternetShortcut", L"HotKey", L"1616", szFile);
    CHECK(Shortcut_GetKey(szFile, &fModifiers, &vkKey));
    CHECK_INT(vkKey, 'P');
    CHECK_INT(fModifiers, MOD_CONTROL | MOD_ALT);
    End();
}

static void the_shell_takes_them_and_starts_the_shortcut(void)
{
    Fixture_Reset();
    MakeShortcut(L"user\\Games\\Solitaire.lnk", 'N', HOTKEYF_CONTROL | HOTKEYF_ALT);

    ShortcutKeys_Take(TRUE);
    CHECK(WaitFor(CTRL_ALT_N));

    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SHORTCUTS, 0);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"user\\Games\\Solitaire.lnk"));

    /* A number nobody has. */
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SHORTCUTS + 1, 0);
    CHECK_INT(g_outside.cLaunches, 1);

    ShortcutKeys_Take(FALSE);
    CHECK_INT(g_outside.afShortcutKeys[0], 0);
    End();
}

static void a_changed_group_gives_new_keys(void)
{
    Fixture_Reset();
    ShortcutKeys_Take(TRUE);
    MakeShortcut(L"user\\Games\\Solitaire.lnk", 'N', HOTKEYF_CONTROL | HOTKEYF_ALT);
    Reread();
    CHECK(WaitFor(CTRL_ALT_N));

    DeleteFileW(Fixture_Path(L"user\\Games\\Solitaire.lnk"));
    Reread();
    CHECK(WaitFor(0));
    End();
}

static void beside_explorer_nothing_is_taken(void)
{
    int i;

    Fixture_Reset();
    MakeShortcut(L"user\\Games\\Solitaire.lnk", 'N', HOTKEYF_CONTROL | HOTKEYF_ALT);
    Reread();
    for (i = 0; i < 20; i++)
    {
        Pump();
        Sleep(5);
    }
    CHECK_INT(g_outside.afShortcutKeys[0], 0);
    End();
}

static void windows_s_f_and_q_go_to_the_find_box(void)
{
    static const int c_aid[] = { HOTKEY_FIND, HOTKEY_FINDFILE, HOTKEY_FINDANY };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aid); i++)
    {
        Fixture_Reset();
        SendMessageW(g_hwndFrame, WM_HOTKEY, (WPARAM)c_aid[i], 0);
        Pump();
        CHECK_STR(Focus(), L"find box");
    }
}

static void windows_pause_shows_the_system(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SYSTEM, 0);
    CHECK_INT(g_outside.cStarted, 1);

    g_outside.fHasAppHost = TRUE;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SYSTEM, 0);
    CHECK_STR(g_outside.szApp, L"ms-settings:about");
}

static void PressAppKey(UINT uCommand)
{
    SendMessageW(g_hwndFrame, RegisterWindowMessageW(L"SHELLHOOK"), 12, MAKELPARAM(0, uCommand));
}

static void the_browser_and_calculator_keys_start_them(void)
{
    Fixture_Reset();
    g_outside.pszProgram = L"C:\\Browser\\browser.exe";
    PressAppKey(7);
    CHECK_STR(g_outside.szLaunched, L"C:\\Browser\\browser.exe");
    PressAppKey(18);
    CHECK_STR(g_outside.szLaunched, L"calc.exe");

    g_outside.pszProgram = NULL;
    PressAppKey(15);
    CHECK_STR(g_outside.szLaunched, L"mailto:");
    CHECK_INT(g_outside.cLaunches, 3);
    CHECK_INT(g_outside.cVolumeKeys, 0);
}

void Tests_ShortcutKeys(void)
{
    Test_Suite("Keys of shortcuts, and more of Explorer's");

    RUN(the_key_of_a_shortcut_is_read_from_its_file);
    RUN(a_page_can_have_a_key_too);
    RUN(the_shell_takes_them_and_starts_the_shortcut);
    RUN(a_changed_group_gives_new_keys);
    RUN(beside_explorer_nothing_is_taken);
    RUN(windows_s_f_and_q_go_to_the_find_box);
    RUN(windows_pause_shows_the_system);
    RUN(the_browser_and_calculator_keys_start_them);
}
