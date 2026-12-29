/*
 * TEST_WIFI.C
 *   The list of wireless networks. The networks are made up, and joining
 *   one only notes which, and with what password.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "status.h"
#include "util.h"
#include "wifi.h"

static WIFINET s_aNets[4];

static void SetNet(UINT i, const WCHAR *pszName, int nAsks, const WCHAR *pszProfile, BOOL fJoined)
{
    ZeroMemory(&s_aNets[i], sizeof(s_aNets[i]));
    Str_Copy(s_aNets[i].szName, ARRAYSIZE(s_aNets[i].szName), pszName);
    Str_Copy(s_aNets[i].szProfile, ARRAYSIZE(s_aNets[i].szProfile), pszProfile);
    s_aNets[i].nAsks = nAsks;
    s_aNets[i].uSignal = 90 - 10 * i;
    s_aNets[i].fJoined = fJoined;
}

static void Begin(void)
{
    Fixture_Reset();
    SetNet(0, L"Home", WIFI_ASKS_PASSWORD, L"", FALSE);
    SetNet(1, L"Cafe", WIFI_OPEN, L"", FALSE);
    SetNet(2, L"Office", WIFI_ASKS_MORE, L"", FALSE);
    SetNet(3, L"Friend", WIFI_ASKS_PASSWORD, L"Friend", FALSE);
    g_outside.fHasWifi = TRUE;
    g_outside.pNets = s_aNets;
    g_outside.cNets = 4;
}

static void Open(void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    Status_Open(STATUS_NETWORK, FALSE);
    Pump();
    CHECK(DialogCameUp());
}

static void Choose(HWND hwndDlg, int i)
{
    Dialog_Choose(hwndDlg, IDC_WIFILIST, i);
}

static const WCHAR *Text(HWND hwndDlg, int nControl)
{
    static WCHAR s_szText[256];

    GetDlgItemTextW(hwndDlg, nControl, s_szText, ARRAYSIZE(s_szText));
    return s_szText;
}

static BOOL IsOn(HWND hwndDlg, int nControl)
{
    return GetFocus() == GetDlgItem(hwndDlg, nControl);
}

static void JoinHome(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WIFILIST), L"Home, password, signal 90%");
    CHECK(IsOn(hwndDlg, IDC_WIFILIST));

    /* Enter on the list asks for the password first. */
    Dialog_Press(hwndDlg, IDOK);
    CHECK(IsOn(hwndDlg, IDC_WIFIPASSWORD));
    CHECK_INT(g_outside.cJoins, 0);

    /* One that cannot be right is not even tried. */
    Dialog_SetText(hwndDlg, IDC_WIFIPASSWORD, L"seven77");
    Dialog_Press(hwndDlg, IDOK);
    CHECK_INT(g_outside.cJoins, 0);
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"A Wi-Fi password has at least 8 characters.");
    CHECK(IsOn(hwndDlg, IDC_WIFIPASSWORD));

    Dialog_SetText(hwndDlg, IDC_WIFIPASSWORD, L"not this one");
    Dialog_Press(hwndDlg, IDOK);
    CHECK_STR(g_outside.szJoined, L"Home");
    CHECK_STR(g_outside.szPassword, L"not this one");
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"Connecting to Home...");
    Dialog_Press(hwndDlg, IDOK);
    CHECK_INT(g_outside.cJoins, 1);

    /* A new network that refused is not kept, or Windows would try it for ever. */
    SendMessageW(hwndDlg, WM_WIFI, WIFI_REFUSED, TRUE);
    CHECK_INT(g_outside.cDropped, 1);
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"Could not connect to Home. The password may be wrong.");
    CHECK(IsOn(hwndDlg, IDC_WIFIPASSWORD));

    Dialog_SetText(hwndDlg, IDC_WIFIPASSWORD, L"tea & cake");
    Dialog_Press(hwndDlg, IDOK);
    SetNet(0, L"Home", WIFI_ASKS_PASSWORD, L"Home", TRUE);
    SendMessageW(hwndDlg, WM_WIFI, WIFI_JOINED, 0);
    CHECK_STR(g_outside.szPassword, L"tea & cake");
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"Connected to Home.");
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WIFILIST), L"Home, connected, signal 90%");
    CHECK(IsOn(hwndDlg, IDC_WIFILIST));
    CHECK_STR(Text(hwndDlg, IDC_WIFIPASSWORD), L"");
    CHECK_INT(g_outside.cDropped, 1);

    Dialog_Press(hwndDlg, IDOK);
    CHECK_INT(g_outside.cLeft, 1);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_network_is_joined_with_its_password_and_left_again(void)
{
    Begin();
    Open(JoinHome);
}

static void JoinOthers(HWND hwndDlg)
{
    Choose(hwndDlg, 1);
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_WIFIPASSWORD)));
    Dialog_Press(hwndDlg, IDOK);
    CHECK_STR(g_outside.szJoined, L"Cafe");
    SendMessageW(hwndDlg, WM_WIFI, WIFI_REFUSED, FALSE);
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"Could not connect to Cafe.");

    /* One that Windows knows needs no password, and can be forgotten. */
    Choose(hwndDlg, 3);
    Dialog_Press(hwndDlg, IDOK);
    CHECK_STR(g_outside.szJoined, L"Friend");
    CHECK_STR(g_outside.szPassword, L"");
    SendMessageW(hwndDlg, WM_WIFI, WIFI_JOINED, 0);
    Dialog_Press(hwndDlg, IDC_WIFIFORGET);
    CHECK_STR(g_outside.szForgotten, L"Friend");

    /* What is typed is not lost when the list is read again meanwhile. */
    Choose(hwndDlg, 0);
    Dialog_SetText(hwndDlg, IDC_WIFIPASSWORD, L"half a pass");
    g_outside.cNets = 3;
    SendMessageW(hwndDlg, WM_WIFI, WIFI_LOOKED, 0);
    CHECK_STR(Text(hwndDlg, IDC_WIFIPASSWORD), L"half a pass");
    CHECK_STR(Text(hwndDlg, IDC_WIFISTATUS), L"Networks in reach: 3");

    /* A list that is filled again is read again: not for a signal a little better. */
    s_aNets[0].uSignal += 5;
    SendMessageW(hwndDlg, WM_WIFI, WIFI_LOOKED, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WIFILIST), L"Home, password, signal 90%");

    /* Windows asks for a user name itself. */
    g_outside.fHasAppHost = TRUE;
    Choose(hwndDlg, 2);
    Dialog_Press(hwndDlg, IDOK);
    CHECK_STR(g_outside.szApp, L"ms-settings:network-wifi");
    CHECK_INT(g_outside.cJoins, 2);
}

static void open_known_and_office_networks_each_go_their_way(void)
{
    Begin();
    Open(JoinOthers);
}

static void TypeWhileItGoes(HWND hwndDlg)
{
    Dialog_Press(hwndDlg, IDOK);
    CHECK(IsOn(hwndDlg, IDC_WIFIPASSWORD));
    g_outside.pNets = s_aNets + 1;
    g_outside.cNets = 3;
    SendMessageW(hwndDlg, WM_WIFI, WIFI_LOOKED, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_WIFILIST), L"Cafe, open to everyone, signal 80%");
    CHECK(IsOn(hwndDlg, IDC_WIFILIST));
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_network_that_goes_while_its_password_is_typed_leaves_the_keyboard_on_the_list(void)
{
    Begin();
    Open(TypeWhileItGoes);
}

static void LookAtDenied(HWND hwndDlg)
{
    CHECK(StrStrW(Dialog_SelectedEntry(hwndDlg, IDC_WIFILIST), L"location") != NULL);
    Dialog_Press(hwndDlg, IDOK);
}

static void where_windows_shows_no_networks_the_way_to_allow_it_is_open(void)
{
    Begin();
    g_outside.cNets = 0;
    g_outside.fWifiDenied = TRUE;
    g_outside.fHasAppHost = TRUE;
    Open(LookAtDenied);
    CHECK_STR(g_outside.szApp, L"ms-settings:privacy-location");
}

static void a_profile_holds_any_name_and_password(void)
{
    static const BYTE c_abName[] = { 'A', '&', 'B' };
    WCHAR szXml[2048];
    WIFINET net;

    ZeroMemory(&net, sizeof(net));
    Str_Copy(net.szName, ARRAYSIZE(net.szName), L"A&B");
    CopyMemory(net.abName, c_abName, sizeof(c_abName));
    net.cbName = sizeof(c_abName);
    net.nAuth = 9;
    net.nCipher = 4;

    CHECK(Wifi_MakeProfile(&net, L"x<y>12345", szXml, ARRAYSIZE(szXml)));
    CHECK(StrStrW(szXml, L"<name>A&#38;B</name>") != NULL);
    CHECK(StrStrW(szXml, L"<hex>412642</hex>") != NULL);
    CHECK(StrStrW(szXml, L"<authentication>WPA3SAE</authentication><encryption>AES</encryption>") != NULL);
    CHECK(StrStrW(szXml, L"<keyMaterial>x&#60;y&#62;12345</keyMaterial>") != NULL);
    CHECK(!Wifi_MakeProfile(&net, L"x<y>12345", szXml, 300));
}

void Tests_Wifi(void)
{
    Test_Suite("Wireless networks");
    RUN(a_network_is_joined_with_its_password_and_left_again);
    RUN(open_known_and_office_networks_each_go_their_way);
    RUN(a_network_that_goes_while_its_password_is_typed_leaves_the_keyboard_on_the_list);
    RUN(where_windows_shows_no_networks_the_way_to_allow_it_is_open);
    RUN(a_profile_holds_any_name_and_password);
}
