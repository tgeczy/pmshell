/*
 * TEST_INPUTPANEL.C
 *   Windows+period, Windows+V, Windows+H and the touch keyboard.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "fixture.h"
#include "test.h"
#include "appwatch.h"
#include "dictation.h"
#include "hotkeys.h"
#include "inputpanel.h"
#include "resource.h"
#include "status.h"
#include "util.h"
#include "volumebox.h"

static void Press(int idHotKey)
{
    SendMessageW(g_hwndFrame, WM_HOTKEY, (WPARAM)idHotKey, 0);
}

static void the_keys_are_taken_only_where_they_do_something(void)
{
    Fixture_Reset();
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_EMOJI], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_CLIPBOARD], 0);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_DICTATION], Windows_IsAtLeast(6, 0) ? MOD_WIN | MOD_NOREPEAT : 0);
    HotKeys_Take(FALSE);

    g_outside.fHasAppHost = TRUE;
    HotKeys_Take(TRUE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_EMOJI], MOD_WIN | MOD_NOREPEAT);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_EMOJITOO], MOD_WIN | MOD_NOREPEAT);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_CLIPBOARD], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_EMOJI], 0);
}

static void windows_period_opens_the_emoji(void)
{
    Fixture_Reset();
    Press(HOTKEY_EMOJI);
    CHECK_INT(g_outside.nPanel, INPUTPANEL_EMOJI);
    Press(HOTKEY_EMOJITOO);
    CHECK_INT(g_outside.cPanels, 2);
    CHECK_INT(g_outside.nPanel, INPUTPANEL_EMOJI);
}

static void windows_v_says_when_windows_keeps_nothing(void)
{
    Fixture_Reset();
    g_outside.nAnswer = IDCANCEL;
    Press(HOTKEY_CLIPBOARD);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_outside.cPanels, 0);
    CHECK_STR(g_outside.szApp, L"");

    g_outside.nAnswer = IDOK;
    Press(HOTKEY_CLIPBOARD);
    CHECK_STR(g_outside.szApp, L"ms-settings:clipboard");
    CHECK_INT(g_outside.cPanels, 0);

    /* Where the service of Windows is turned off, Settings cannot help. */
    g_outside.nClipboard = CLIPBOARD_NOSERVICE;
    g_outside.szApp[0] = L'\0';
    Press(HOTKEY_CLIPBOARD);
    CHECK_INT(g_outside.cMessages, 3);
    CHECK_STR(g_outside.szApp, L"");
    CHECK_INT(g_outside.cPanels, 0);

    g_outside.nClipboard = CLIPBOARD_KEPT;
    Press(HOTKEY_CLIPBOARD);
    CHECK_INT(g_outside.cMessages, 3);
    CHECK_INT(g_outside.nPanel, INPUTPANEL_CLIPBOARD);
}

static void windows_h_dictates_or_starts_what_an_older_windows_has(void)
{
    Fixture_Reset();
    g_outside.fHasDictation = TRUE;
    Press(HOTKEY_DICTATION);
    CHECK_INT(g_outside.cDictations, 1);
    CHECK_INT(g_outside.cStarted, 0);

    g_outside.fHasDictation = FALSE;
    Press(HOTKEY_DICTATION);
    CHECK_INT(g_outside.cStarted, 1);
    CHECK(StrStrIW(g_outside.szStarted, L"VoiceAccess.exe") != NULL || StrStrIW(g_outside.szStarted, L"sapisvr.exe") != NULL);

    g_outside.fStartFails = TRUE;
    Press(HOTKEY_DICTATION);
    CHECK_INT(g_outside.cMessages, 1);
}

static void dictation_tells_how_it_goes(void)
{
    HWND hwndBox;

    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_DICTATION, DICTATION_LISTENING, 0);
    hwndBox = FindWindowW(VOLUMEBOX_CLASS, L"Dictation");
    CHECK(hwndBox != NULL);
    CHECK(FindWindowExW(hwndBox, NULL, L"STATIC", L"Listening") != NULL);
    SendMessageW(g_hwndFrame, WM_DICTATION, DICTATION_STOPPED, 0);
    CHECK(FindWindowExW(hwndBox, NULL, L"STATIC", L"Stopped") != NULL);
    DestroyWindow(hwndBox);
    CHECK_INT(g_outside.cMessages, 0);

    /* Where Settings can put it right, OK goes there. */
    SendMessageW(g_hwndFrame, WM_DICTATION, DICTATION_NOTALLOWED, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_STR(g_outside.szApp, L"ms-settings:privacy-speech");
    SendMessageW(g_hwndFrame, WM_DICTATION, DICTATION_MICROPHONEOFF, 0);
    CHECK_STR(g_outside.szApp, L"ms-settings:privacy-microphone");
    CHECK(StrStrW(g_outside.szMessage, L"microphone") != NULL);

    g_outside.szApp[0] = L'\0';
    SendMessageW(g_hwndFrame, WM_DICTATION, DICTATION_NOTEXTFIELD, 0);
    CHECK_INT(g_outside.cMessages, 3);
    CHECK_STR(g_outside.szApp, L"");
}

static void a_panel_that_does_not_come_is_told(void)
{
    Fixture_Reset();
    SendMessageW(g_hwndFrame, WM_PANELFAILED, INPUTPANEL_EMOJI, 0);
    CHECK_INT(g_outside.cMessages, 1);
    CHECK(StrStrW(g_outside.szMessage, L"Emoji") != NULL);
}

static void a_screen_to_touch_has_a_line_for_its_keyboard(void)
{
    WCHAR szText[128];

    Fixture_Reset();
    CHECK(!Status_GetText(STATUS_TOUCH, szText, ARRAYSIZE(szText)));
    g_outside.fHasTouch = TRUE;
    CHECK(Status_GetText(STATUS_TOUCH, szText, ARRAYSIZE(szText)));
    CHECK_STR(szText, L"Touch keyboard");
    Status_Open(STATUS_TOUCH, FALSE);
    CHECK_INT(g_outside.nPanel, INPUTPANEL_KEYBOARD);
    CHECK_INT(g_outside.cStarted, 0);

    /* The other one Windows has. */
    Status_Open(STATUS_TOUCH, TRUE);
    CHECK_STR(g_outside.szStarted, L"osk.exe");
}

static void nobody_is_left_on_the_empty_desktop_of_the_apps(void)
{
    Fixture_Reset();
    AppWatch_Start();
    g_outside.hwndFront = g_hwndMDI;
    SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);

    /* While an app is on its way it may yet come. */
    g_outside.fHostInFront = TRUE;
    g_outside.fHostBusy = TRUE;
    g_outside.hwndFront = NULL;
    SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);
    CHECK_INT(g_outside.cSwitches, 0);

    /* The host may be kept for a panel, so it is not idle; the user is stranded all the same. */
    g_outside.fHostBusy = FALSE;
    CHECK(!g_outside.fAppHostIdle);
    SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);
    CHECK_INT(g_outside.cSwitches, 1);
    CHECK(g_outside.hwndSwitchedTo == g_hwndMDI);
    KillTimer(g_hwndFrame, IDT_APPWATCH);
}

void Tests_InputPanel(void)
{
    Test_Suite("Emoji, clipboard, dictation and the touch keyboard");

    RUN(the_keys_are_taken_only_where_they_do_something);
    RUN(windows_period_opens_the_emoji);
    RUN(windows_v_says_when_windows_keeps_nothing);
    RUN(windows_h_dictates_or_starts_what_an_older_windows_has);
    RUN(dictation_tells_how_it_goes);
    RUN(a_panel_that_does_not_come_is_told);
    RUN(a_screen_to_touch_has_a_line_for_its_keyboard);
    RUN(nobody_is_left_on_the_empty_desktop_of_the_apps);
}
