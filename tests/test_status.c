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

#include <dbt.h>

#include "clock.h"
#include "environ.h"
#include "hotkeys.h"
#include "network.h"
#include "notify.h"
#include "settings.h"
#include "status.h"
#include "sysint.h"
#include "util.h"
#include "volumebox.h"

static WCHAR s_szText[256];
static WCHAR s_szEnd[256];

static const WCHAR *Say(int nWhat)
{
    if (!Status_GetText(nWhat, s_szText, ARRAYSIZE(s_szText)))
        lstrcpyW(s_szText, L"none");
    return s_szText;
}

static const WCHAR *SoundPage(void)
{
    return Windows_IsAtLeast(6, 0) ? L"control.exe mmsys.cpl" :
        Windows_IsAtLeast(5, 1) ? L"control.exe mmsys.cpl,,2" : L"control.exe mmsys.cpl,,1";
}

static const WCHAR *Mixer(void)
{
    return Windows_IsAtLeast(6, 0) ? L"sndvol.exe" : L"sndvol32.exe";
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
    CHECK_STR(Say(STATUS_VOLUME), L"Volume: no sound device");
    Status_Open(STATUS_VOLUME, FALSE);
    CHECK_STR(g_outside.szStarted, SoundPage());

    CHECK_STR(Say(STATUS_NETWORK), L"Network: not connected");
    g_outside.nNetwork = NETWORK_INTERNET;
    CHECK_STR(Say(STATUS_NETWORK), L"Network: connected");
    g_outside.pszNetwork = L"Home";
    CHECK_STR(Say(STATUS_NETWORK), L"Network: Home");
    g_outside.nNetwork = NETWORK_LOCAL;
    CHECK_STR(Say(STATUS_NETWORK), L"Network: Home, without internet");
}

static void drives_that_can_be_unplugged_have_a_line(void)
{
    Fixture_Reset();
    CHECK_STR(Say(STATUS_DRIVES), L"none");
    g_outside.dwRemovable = (1u << 4) | (1u << 6);
    CHECK_STR(Say(STATUS_DRIVES), L"Safely remove hardware: E:, G:");
    Status_Open(STATUS_DRIVES, FALSE);
    CHECK_STR(g_outside.szStarted, L"rundll32.exe shell32.dll,Control_RunDLL hotplug.dll");
}

static void Plug(WPARAM wWhat, WORD wFlags)
{
    DEV_BROADCAST_VOLUME dbv;

    ZeroMemory(&dbv, sizeof(dbv));
    dbv.dbcv_size = sizeof(dbv);
    dbv.dbcv_devicetype = DBT_DEVTYP_VOLUME;
    dbv.dbcv_unitmask = 1u << 4;
    dbv.dbcv_flags = wFlags;
    SendMessageW(g_hwndFrame, WM_DEVICECHANGE, wWhat, (LPARAM)&dbv);
}

static void a_drive_that_comes_is_told_and_enter_opens_it(void)
{
    DWORD idBefore;

    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    Plug(DBT_DEVICEARRIVAL, 0);
    CHECK_STR(Notify_Get(0)->szText, L"Drive E: is ready.");
    Notify_Click(Notify_Get(0)->idNote);
    CHECK_STR(g_outside.szLaunched, L"E:\\");

    Plug(DBT_DEVICEREMOVECOMPLETE, 0);
    CHECK_STR(Notify_Get(0)->szText, L"Drive E: has been removed.");
    idBefore = Notify_Get(0)->idNote;

    /* Not a drive on the network, and nothing where Explorer tells of it. */
    Plug(DBT_DEVICEARRIVAL, DBTF_NET);
    g_outside.fIsShell = FALSE;
    Plug(DBT_DEVICEARRIVAL, 0);
    CHECK_INT(Notify_Get(0)->idNote, idBefore);
    Notify_Stop();
}

static void windows_space_shows_the_language_of_the_keyboard(void)
{
    HWND hwndBox;

    Fixture_Reset();
    g_outside.pszLanguage = L"Hungarian";
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_LANGUAGE, 0);
    hwndBox = FindWindowW(VOLUMEBOX_CLASS, L"Keyboard");
    CHECK(hwndBox != NULL);
    CHECK(FindWindowExW(hwndBox, NULL, L"STATIC", L"Hungarian") != NULL);

    /* The volume has a box of its own. */
    VolumeBox_Show(NULL);
    CHECK(FindWindowW(VOLUMEBOX_CLASS, L"Keyboard") == NULL);
    hwndBox = FindWindowW(VOLUMEBOX_CLASS, NULL);
    CHECK(hwndBox != NULL);
    DestroyWindow(hwndBox);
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
    CHECK_STR(g_outside.szStarted, SoundPage());
}

static void the_user_says_what_the_volume_opens(void)
{
    Fixture_Reset();
    Status_Open(STATUS_VOLUME, FALSE);
    CHECK_STR(g_outside.szStarted, Mixer());

    /* The Applications key has the other one. */
    g_settings.nVolumeOpens = VOLUMEOPENS_SOUND;
    Status_Open(STATUS_VOLUME, FALSE);
    CHECK_STR(g_outside.szStarted, SoundPage());
    Status_Open(STATUS_VOLUME, TRUE);
    CHECK_STR(g_outside.szStarted, Mixer());
    CHECK_INT(g_outside.cStarted, 3);

    /* A Windows that cannot open Settings has the mixer. */
    g_settings.nVolumeOpens = VOLUMEOPENS_SETTINGS;
    Status_Open(STATUS_VOLUME, FALSE);
    CHECK_INT(g_outside.cStarted, 4);
    CHECK_STR(g_outside.szStarted, Mixer());
    g_outside.fHasAppHost = TRUE;
    Status_Open(STATUS_VOLUME, FALSE);
    CHECK_STR(g_outside.szApp, L"ms-settings:apps-volume");

    /* Escape in the menu leaves the list as it was. */
    g_settings.nVolumeOpens = VOLUMEOPENS_MENU;
    CHECK(!Status_Open(STATUS_VOLUME, FALSE));
    CHECK_INT(g_outside.cMenuItems, 3);
    CHECK_INT(g_outside.cStarted, 4);
    g_outside.iMenuChoice = 2;
    CHECK(Status_Open(STATUS_VOLUME, FALSE));
    CHECK_STR(g_outside.szStarted, SoundPage());
    g_outside.fHasAppHost = FALSE;
    g_outside.iMenuChoice = 1;
    CHECK(Status_Open(STATUS_VOLUME, FALSE));
    CHECK_INT(g_outside.cMenuItems, 2);
    CHECK_STR(g_outside.szStarted, Mixer());
    g_settings.nVolumeOpens = VOLUMEOPENS_MIXER;
}

static void the_network_opens_settings_where_it_can(void)
{
    Fixture_Reset();
    Status_Open(STATUS_NETWORK, FALSE);
    CHECK_STR(g_outside.szStarted, L"control.exe ncpa.cpl");
    g_outside.fHasAppHost = TRUE;
    Status_Open(STATUS_NETWORK, FALSE);
    CHECK_STR(g_outside.szApp, L"ms-settings:network-status");
}

static void the_user_says_what_the_network_opens(void)
{
    Fixture_Reset();
    g_outside.fHasAppHost = TRUE;
    g_outside.fHasWifi = TRUE;
    g_settings.nNetworkOpens = NETWORKOPENS_CONNECTIONS;
    Status_Open(STATUS_NETWORK, FALSE);
    CHECK_STR(g_outside.szStarted, L"control.exe ncpa.cpl");

    /* Escape in the menu leaves the list as it was. */
    g_settings.nNetworkOpens = NETWORKOPENS_MENU;
    CHECK(!Status_Open(STATUS_NETWORK, FALSE));
    CHECK_INT(g_outside.cMenuItems, 3);
    CHECK_INT(g_outside.cStarted, 1);
    g_outside.iMenuChoice = 2;
    CHECK(Status_Open(STATUS_NETWORK, FALSE));
    CHECK_STR(g_outside.szApp, L"ms-settings:network-status");

    /* Without a wireless card there is no list to open. */
    g_outside.fHasWifi = FALSE;
    g_outside.iMenuChoice = 2;
    CHECK(Status_Open(STATUS_NETWORK, FALSE));
    CHECK_INT(g_outside.cMenuItems, 2);
    CHECK_INT(g_outside.cStarted, 2);
    g_settings.nNetworkOpens = NETWORKOPENS_LIST;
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

static WCHAR s_szAfter[256];

static void PressAgain(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    g_outside.uVolume = 40;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    lstrcpynW(s_szEnd, Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), ARRAYSIZE(s_szEnd));
    SendMessageW(hwndList, WM_KEYDOWN, VK_DOWN, 0);
    g_outside.nNetwork = NETWORK_INTERNET;
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    lstrcpynW(s_szAfter, Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), ARRAYSIZE(s_szAfter));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void windows_b_again_reads_the_list_again_and_stays_on_its_line(void)
{
    Fixture_Reset();
    g_outside.uVolume = 30;
    Open(PressAgain);
    CHECK_STR(s_szEnd, L"Volume: 40%");
    CHECK_STR(s_szAfter, L"Network: connected");
}

static const WCHAR *Variable(const WCHAR *pszName)
{
    if (GetEnvironmentVariableW(pszName, s_szText, ARRAYSIZE(s_szText)) == 0)
        lstrcpyW(s_szText, L"none");
    return s_szText;
}

static void a_changed_variable_reaches_the_programs_started_from_now_on(void)
{
    static const WCHAR c_szzBefore[] = L"=C:=C:\\\0PMT_GONE=1\0PMT_KEPT=1\0PMT_NEW=old\0";
    static const WCHAR c_szzNow[] = L"=C:=D:\\\0PMT_ADDED=a=b\0PMT_KEPT=1\0pmt_new=new\0";

    Fixture_Reset();
    SetEnvironmentVariableW(L"PMT_GONE", L"1");
    SetEnvironmentVariableW(L"PMT_KEPT", L"mine");
    SetEnvironmentVariableW(L"PMT_NEW", L"old");
    Environ_Apply(c_szzBefore, c_szzNow);
    CHECK_STR(Variable(L"PMT_GONE"), L"none");
    CHECK_STR(Variable(L"PMT_KEPT"), L"mine");
    CHECK_STR(Variable(L"PMT_NEW"), L"new");
    CHECK_STR(Variable(L"PMT_ADDED"), L"a=b");

    SendMessageW(g_hwndFrame, WM_SETTINGCHANGE, 0, (LPARAM)L"intl");
    CHECK_INT(g_outside.cEnvironment, 0);
    SendMessageW(g_hwndFrame, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment");
    CHECK_INT(g_outside.cEnvironment, 1);
}

void Tests_Status(void)
{
    Test_Suite("Volume, network, battery and clock");

    RUN(the_volume_and_the_network_are_told_in_words);
    RUN(drives_that_can_be_unplugged_have_a_line);
    RUN(a_drive_that_comes_is_told_and_enter_opens_it);
    RUN(windows_space_shows_the_language_of_the_keyboard);
    RUN(a_battery_is_told_only_where_there_is_one);
    RUN(the_clock_is_at_the_end_of_windows_b);
    RUN(the_menu_of_the_volume_is_the_sound_settings);
    RUN(the_user_says_what_the_volume_opens);
    RUN(the_network_opens_settings_where_it_can);
    RUN(the_user_says_what_the_network_opens);
    RUN(the_bar_has_a_clock_in_place_of_explorer);
    RUN(windows_b_again_reads_the_list_again_and_stays_on_its_line);
    RUN(a_changed_variable_reaches_the_programs_started_from_now_on);
}
