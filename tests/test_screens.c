/*
 * TEST_SCREENS.C
 *   Windows+P: which screens to use.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "hotkeys.h"
#include "notify.h"
#include "screens.h"
#include "sysint.h"
#include "util.h"

static WCHAR s_szFirst[128];    /* the line it opened on */
static WCHAR s_szLast[128];     /* the one it was left on */
static BOOL  s_fListFocused;

static void Look(HWND hwndDlg)
{
    s_fListFocused = GetFocus() == GetDlgItem(hwndDlg, IDC_SCREENS);
    Str_Copy(s_szFirst, ARRAYSIZE(s_szFirst), Dialog_SelectedEntry(hwndDlg, IDC_SCREENS));
}

static void LookAndEscape(HWND hwndDlg)
{
    Look(hwndDlg);
    CHECK_INT(Dialog_EntryCount(hwndDlg, IDC_SCREENS), SCREENS_CHOICES);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void ChooseExtend(HWND hwndDlg)
{
    Look(hwndDlg);
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_SCREENS, L"Extend"));
    Dialog_Press(hwndDlg, IDOK);
}

static void PressItAgain(HWND hwndDlg)
{
    Look(hwndDlg);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SCREENS, 0);
    Str_Copy(s_szLast, ARRAYSIZE(s_szLast), Dialog_SelectedEntry(hwndDlg, IDC_SCREENS));
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_SCREENS));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void PressWindowsP(void (*pfnInDialog)(HWND hwndDlg))
{
    s_szFirst[0] = s_szLast[0] = L'\0';
    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_SCREENS, 0);
    CHECK(DialogCameUp());
    Pump();
}

static void it_starts_on_what_is_chosen_now(void)
{
    Fixture_Reset();
    g_outside.nScreens = SCREENS_SAME;
    PressWindowsP(LookAndEscape);
    CHECK_STR(s_szFirst, L"Duplicate, current");
    CHECK(s_fListFocused);
    CHECK_INT(g_outside.cScreensSet, 0);
}

static void enter_does_it(void)
{
    Fixture_Reset();
    g_outside.nScreens = SCREENS_FIRST;
    PressWindowsP(ChooseExtend);
    CHECK_INT(g_outside.nScreens, SCREENS_WIDER);
    CHECK_INT(g_outside.cMessages, 0);
}

static void a_windows_that_does_not_say_which_still_gives_the_choice(void)
{
    Fixture_Reset();
    g_outside.nScreens = -1;
    PressWindowsP(LookAndEscape);
    CHECK_STR(s_szFirst, L"PC screen only");
}

static void the_same_key_goes_on_and_around(void)
{
    Fixture_Reset();
    g_outside.nScreens = SCREENS_FIRST;
    PressWindowsP(PressItAgain);
    CHECK_STR(s_szLast, L"Duplicate");

    g_outside.nScreens = SCREENS_SECOND;
    PressWindowsP(PressItAgain);
    CHECK_STR(s_szLast, L"PC screen only");
}

static void without_a_second_screen_it_says_so(void)
{
    Fixture_Reset();
    g_outside.nScreens = SCREENS_FIRST;
    g_outside.fScreensFail = TRUE;
    PressWindowsP(ChooseExtend);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_STR(g_outside.szMessage, Str_Load(IDS_SCREENSFAIL));
    CHECK_INT(g_outside.nScreens, SCREENS_FIRST);
}

static void the_key_is_taken_where_windows_can(void)
{
    Fixture_Reset();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SCREENS], MOD_WIN);
    HotKeys_Take(FALSE);

    /* Windows 7 has it, and shows a list of its own. That is no cause for complaint. */
    g_outside.idKeyHeld = HOTKEY_SCREENS;
    HotKeys_Take(TRUE);
    CHECK(Notify_Get(0) == NULL);
    HotKeys_Take(FALSE);
    g_outside.idKeyHeld = 0;

    g_outside.fNoScreens = TRUE;
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_SCREENS], 0);
    HotKeys_Take(FALSE);
}

void Tests_Screens(void)
{
    Test_Suite("Windows+P");

    RUN(it_starts_on_what_is_chosen_now);
    RUN(enter_does_it);
    RUN(a_windows_that_does_not_say_which_still_gives_the_choice);
    RUN(the_same_key_goes_on_and_around);
    RUN(without_a_second_screen_it_says_so);
    RUN(the_key_is_taken_where_windows_can);
}
