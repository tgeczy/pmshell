/*
 * TEST_NUMBERKEYS.C
 *   Windows+1 to Windows+0. The stand-in says of a window that it is of the
 *   program with the first word of its title: C:\Test\Solitaire.exe.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "appwindows.h"
#include "hotkeys.h"
#include "numberkeys.h"
#include "settings.h"
#include "shortcut.h"
#include "util.h"
#include "volumebox.h"

static HWND s_ahwnd[2];
static WCHAR s_szFirst[128];        /* the line the list began on */
static WCHAR s_szAfter[128];        /* and what it says once that is free */

static void Begin(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    CHECK(Shortcut_Create(Fixture_Path(L"user\\Games\\Solitaire.lnk"), L"C:\\Test\\Solitaire.exe"));
    HotKeys_Take(TRUE);
}

static void End(void)
{
    UINT n;

    for (n = 1; n <= NUMBERKEYS; n++)
        NumberKeys_Set(n, NULL);
    for (n = 0; n < ARRAYSIZE(s_ahwnd); n++)
    {
        if (s_ahwnd[n] != NULL)
            DestroyWindow(s_ahwnd[n]);
        s_ahwnd[n] = NULL;
    }
    HotKeys_Take(FALSE);
    Fixture_Reset();
}

static void PickGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games, minimized"));
    Dialog_Press(hwndDlg, IDOK);
}

/* In the list of where to move something. */
static void MoveToGames(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_GROUPS, L"Games"));
    Dialog_Press(hwndDlg, IDOK);
}

/* On Solitaire, the second one there. */
static void GoToSolitaire(void)
{
    Begin();
    OnNextDialog(PickGames);
    Key(VK_F6, 0);
    CHECK(DialogCameUp());
    Key(VK_END, 0);
    CHECK_STR(SelectedItem(), L"Solitaire");
}

static void GiveThird(HWND hwndDlg)
{
    Str_Copy(s_szFirst, ARRAYSIZE(s_szFirst), Dialog_SelectedEntry(hwndDlg, IDC_NUMBERS));
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_NUMBERS), 10);
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_NUMBERS, 9), L"Windows+0, free");
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_NUMBERS));
    Dialog_Choose(hwndDlg, IDC_NUMBERS, 2);
    Dialog_Press(hwndDlg, IDOK);
}

static WCHAR s_szLabel[256];

static void MakeFree(HWND hwndDlg)
{
    GetDlgItemTextW(hwndDlg, IDC_NUMBERSLABEL, s_szLabel, ARRAYSIZE(s_szLabel));
    Str_Copy(s_szFirst, ARRAYSIZE(s_szFirst), Dialog_SelectedEntry(hwndDlg, IDC_NUMBERS));
    Dialog_Key(hwndDlg, IDC_NUMBERS, VK_DELETE, 0);
    Pump();
    Str_Copy(s_szAfter, ARRAYSIZE(s_szAfter), Dialog_SelectedEntry(hwndDlg, IDC_NUMBERS));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void Ask(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_NUMBER, 0);
    CHECK(DialogCameUp());
}

static void Press(UINT nKey, BOOL fShift)
{
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_NUMBERS + nKey - 1 + (fShift ? NUMBERKEYS : 0u), 0);
    Pump();
}

static HWND OpenWindow(const WCHAR *pszTitle)
{
    return CreateWindowExW(0, L"STATIC", pszTitle, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 100, 100, NULL, NULL, NULL,
        NULL);
}

static void a_number_is_given_to_a_program_and_taken_back(void)
{
    WCHAR szPath[MAX_PATH];

    GoToSolitaire();
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_NUMBERS], MOD_WIN | MOD_NOREPEAT);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_NUMBERS + 19], MOD_WIN | MOD_SHIFT | MOD_NOREPEAT);

    Ask(GiveThird);
    CHECK_STR(s_szFirst, L"Windows+1, free");
    CHECK(NumberKeys_Get(3, szPath, ARRAYSIZE(szPath)));
    CHECK_STR(szPath, Fixture_Path(L"user\\Games\\Solitaire.lnk"));

    /* A program has one number: with another one the old one is free. */
    NumberKeys_Set(7, szPath);
    CHECK_INT(NumberKeys_Find(szPath), 7);
    CHECK(!NumberKeys_Get(3, szPath, ARRAYSIZE(szPath)));

    Ask(MakeFree);
    CHECK_STR(s_szFirst, L"Windows+7, Solitaire");
    CHECK_STR(s_szLabel, L"Solitaire is already assigned to Windows+7. To change that, choose another key:");
    CHECK_STR(s_szAfter, L"Windows+7, free");
    CHECK(!NumberKeys_Get(7, szPath, ARRAYSIZE(szPath)));
    End();
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_NUMBERS], 0);
}

static void the_key_starts_the_program_and_then_goes_through_its_windows(void)
{
    GoToSolitaire();

    /* One that is free only says so, the next one too while the box is still there. */
    Press(3, FALSE);
    CHECK(FindWindowW(VOLUMEBOX_CLASS, L"Windows+3") != NULL);
    Press(1, FALSE);
    CHECK(FindWindowW(VOLUMEBOX_CLASS, L"Windows+3") == NULL);
    CHECK(FindWindowW(VOLUMEBOX_CLASS, L"Windows+1") != NULL);
    CHECK_INT(g_outside.cLaunches, 0);

    NumberKeys_Set(1, Fixture_Path(L"user\\Games\\Solitaire.lnk"));
    Press(1, FALSE);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, Fixture_Path(L"user\\Games\\Solitaire.lnk"));

    /* From another program to the one used last, then to the other one. */
    s_ahwnd[0] = OpenWindow(L"Solitaire, the first");
    s_ahwnd[1] = OpenWindow(L"Solitaire, the second");
    SetWindowPos(s_ahwnd[1], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    Press(1, FALSE);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[1]);
    g_outside.hwndFront = s_ahwnd[1];
    Press(1, FALSE);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[0]);
    CHECK_INT(g_outside.cLaunches, 1);

    /* The only one is minimized, and Shift starts another in any case. */
    DestroyWindow(s_ahwnd[0]);
    s_ahwnd[0] = NULL;
    Press(1, FALSE);
    CHECK(g_outside.hwndMinimized == s_ahwnd[1]);
    Press(1, TRUE);
    CHECK_INT(g_outside.cLaunches, 2);
    End();
}

static void the_number_goes_with_the_program(void)
{
    WCHAR szPath[MAX_PATH];

    Begin();
    CHECK_STR(SelectedItem(), L"Calculator");
    NumberKeys_Set(1, Fixture_Path(L"user\\Calculator.lnk"));

    /* To another group with F7, and then to one more without PMShell. */
    OnNextDialog(MoveToGames);
    Key(VK_F7, 0);
    CHECK(DialogCameUp());
    Settings_GetNumberKey(1, szPath, ARRAYSIZE(szPath));
    CHECK_STR(szPath, Fixture_Path(L"user\\Games\\Calculator.lnk"));
    CHECK(MoveFileW(szPath, Fixture_Path(L"user\\Accessories\\Calculator.lnk")));
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_REFRESH, 0);
    CHECK(NumberKeys_Get(1, szPath, ARRAYSIZE(szPath)));
    CHECK_STR(szPath, Fixture_Path(L"user\\Accessories\\Calculator.lnk"));

    /* The number of a program that is gone is free, but not a place that has no file. */
    DeleteFileW(szPath);
    CHECK(!NumberKeys_Get(1, szPath, ARRAYSIZE(szPath)));
    NumberKeys_Set(2, L"::{645FF040-5081-101B-9F08-00AA002F954E}");
    CHECK(NumberKeys_Get(2, szPath, ARRAYSIZE(szPath)));

    /* Beside Explorer there is nothing to choose. */
    g_outside.fIsShell = FALSE;
    OnNextDialog(MakeFree);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_NUMBER, 0);
    CHECK(!DialogCameUp());
    End();
}

static void a_window_is_known_by_its_name_or_its_file(void)
{
    APPID item, window;

    ZeroMemory(&item, sizeof(item));
    ZeroMemory(&window, sizeof(window));
    CHECK(!AppWindows_IsSame(&item, &window));

    Str_Copy(item.szProgram, MAX_PATH, L"C:\\Test\\browser.exe");
    Str_Copy(window.szProgram, MAX_PATH, L"c:\\test\\Browser.exe");
    CHECK(AppWindows_IsSame(&item, &window));

    /* A page that is a program of its own is not the browser it runs in. */
    Str_Copy(item.szName, ARRAYSIZE(item.szName), L"Browser");
    CHECK(AppWindows_IsSame(&item, &window));
    Str_Copy(window.szName, ARRAYSIZE(window.szName), L"Browser.Page");
    CHECK(!AppWindows_IsSame(&item, &window));

    /* The one that is started finds the real one. */
    ZeroMemory(&item, sizeof(item));
    Str_Copy(item.szProgram, MAX_PATH, L"C:\\Test\\Update.exe");
    Str_Copy(item.szArguments, ARRAYSIZE(item.szArguments), L"--processStart Chat.exe");
    Str_Copy(window.szProgram, MAX_PATH, L"C:\\Test\\app-1.0\\Chat.exe");
    CHECK(AppWindows_IsSame(&item, &window));
    Str_Copy(window.szProgram, MAX_PATH, L"C:\\Test\\Other.exe");
    CHECK(!AppWindows_IsSame(&item, &window));
}

void Tests_NumberKeys(void)
{
    Test_Suite("Windows+1 to Windows+0");

    RUN(a_window_is_known_by_its_name_or_its_file);
    RUN(a_number_is_given_to_a_program_and_taken_back);
    RUN(the_key_starts_the_program_and_then_goes_through_its_windows);
    RUN(the_number_goes_with_the_program);
}
