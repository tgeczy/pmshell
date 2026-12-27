/*
 * TEST_STATUS.C
 *   The volume, the network, the battery and the clock: the last lines of
 *   the list on Windows+B, and the clock on the bar.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"

#include "clock.h"
#include "hotkeys.h"
#include "network.h"
#include "status.h"
#include "sysint.h"

static WCHAR s_szText[256];
static WCHAR s_szEnd[256];

static const WCHAR *Say(int nWhat)
{
    if (!Status_GetText(nWhat, s_szText, ARRAYSIZE(s_szText)))
        lstrcpyW(s_szText, L"none");
    return s_szText;
}

static void the_volume_and_the_network_are_told_in_words(void)
{
    Fixture_Reset();
    g_outside.uVolume = 52;
    CHECK_STR(Say(STATUS_VOLUME), L"Volume: 52%");
    g_outside.fMuted = TRUE;
    CHECK_STR(Say(STATUS_VOLUME), L"Volume: muted, 52%");
    CHECK_INT(g_outside.uVolume, 52);
    CHECK(g_outside.fMuted);
    g_outside.fNoSound = TRUE;
    CHECK_STR(Say(STATUS_VOLUME), L"none");

    CHECK_STR(Say(STATUS_NETWORK), L"Network: not connected");
    g_outside.nNetwork = NETWORK_INTERNET;
    CHECK_STR(Say(STATUS_NETWORK), L"Network: connected");
    g_outside.pszNetwork = L"Home";
    CHECK_STR(Say(STATUS_NETWORK), L"Network: Home");
    g_outside.nNetwork = NETWORK_LOCAL;
    CHECK_STR(Say(STATUS_NETWORK), L"Network: Home, without internet");
}

static void a_battery_is_told_only_where_there_is_one(void)
{
    Fixture_Reset();
    CHECK_STR(Say(STATUS_BATTERY), L"none");

    g_outside.power.BatteryFlag = 0;
    g_outside.power.BatteryLifePercent = 87;
    g_outside.power.BatteryLifeTime = (3 * 60 + 12) * 60;
    CHECK_STR(Say(STATUS_BATTERY), L"Battery: 87%, 3 hours 12 minutes left");
    g_outside.power.BatteryLifeTime = (DWORD)-1;
    CHECK_STR(Say(STATUS_BATTERY), L"Battery: 87%");
    g_outside.power.ACLineStatus = 1;
    CHECK_STR(Say(STATUS_BATTERY), L"Battery: 87%, plugged in");
    g_outside.power.BatteryFlag = 8;
    CHECK_STR(Say(STATUS_BATTERY), L"Battery: 87%, charging");
    g_outside.power.BatteryLifePercent = 255;
    CHECK_STR(Say(STATUS_BATTERY), L"none");
}

static void GoToTheEnd(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    SendMessageW(hwndList, WM_KEYDOWN, VK_END, 0);
    lstrcpynW(s_szEnd, Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), ARRAYSIZE(s_szEnd));
    Dialog_Press(hwndDlg, IDOK);
}

static void MenuOfTheFirst(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDC_TRAYMENU);
}

static void Open(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    CHECK(DialogCameUp());
    Pump();
}

static void the_clock_is_at_the_end_of_windows_b(void)
{
    WCHAR szTime[64];

    Fixture_Reset();
    Status_GetTime(szTime, ARRAYSIZE(szTime));
    Open(GoToTheEnd);
    CHECK(StrCmpNW(s_szEnd, szTime, lstrlenW(szTime) - 5) == 0);
    CHECK(lstrlenW(s_szEnd) > lstrlenW(szTime) + 2);
    CHECK_STR(g_outside.szStarted, L"control.exe timedate.cpl");
}

static void the_menu_of_the_volume_is_the_sound_settings(void)
{
    Fixture_Reset();
    Open(MenuOfTheFirst);
    CHECK_STR(g_outside.szStarted, L"control.exe mmsys.cpl");
}

static void the_network_opens_settings_where_it_can(void)
{
    Fixture_Reset();
    Status_Open(STATUS_NETWORK, FALSE);
    CHECK_STR(g_outside.szStarted, L"control.exe ncpa.cpl");
    g_outside.fHasAppHost = TRUE;
    Status_Open(STATUS_NETWORK, FALSE);
    CHECK_STR(g_outside.szApp, L"ms-settings:network");
}

static HWND FindClock(void)
{
    WCHAR szTime[64], szText[64];
    HWND hwnd = NULL;

    Status_GetTime(szTime, ARRAYSIZE(szTime));
    while ((hwnd = FindWindowExW(g_hwndFrame, hwnd, L"STATIC", NULL)) != NULL)
    {
        GetWindowTextW(hwnd, szText, ARRAYSIZE(szText));
        if (IsWindowVisible(hwnd) && lstrcmpW(szText, szTime) == 0)
            return hwnd;
    }
    return NULL;
}

static void the_bar_has_a_clock_in_place_of_explorer(void)
{
    RECT rc, rcFrame;

    Fixture_Reset();
    CHECK(FindClock() == NULL);
    Clock_Show(TRUE);
    SendMessageW(g_hwndFrame, WM_SIZE, SIZE_RESTORED, MAKELPARAM(780, 500));
    CHECK(FindClock() != NULL);
    GetWindowRect(FindClock(), &rc);
    GetWindowRect(g_hwndFrame, &rcFrame);
    CHECK(rc.right > rc.left + 20 && rc.right <= rcFrame.left + 800);
    Clock_Show(FALSE);
    CHECK(FindClock() == NULL);
}

void Tests_Status(void)
{
    Test_Suite("Volume, network, battery and clock");

    RUN(the_volume_and_the_network_are_told_in_words);
    RUN(a_battery_is_told_only_where_there_is_one);
    RUN(the_clock_is_at_the_end_of_windows_b);
    RUN(the_menu_of_the_volume_is_the_sound_settings);
    RUN(the_network_opens_settings_where_it_can);
    RUN(the_bar_has_a_clock_in_place_of_explorer);
}
