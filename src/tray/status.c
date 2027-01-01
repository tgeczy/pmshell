/*
 * STATUS.C
 *   The volume, the network, the battery and the clock, in words.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "status.h"
#include "appwatch.h"
#include "drives.h"
#include "inputpanel.h"
#include "network.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"
#include "wifidlg.h"
#include "volume.h"

#define BATTERY_NONE        0x80    /* of SYSTEM_POWER_STATUS */
#define BATTERY_CHARGING    0x08
#define PERCENT_UNKNOWN     255
/* The dialog Explorer opens from its icon, the same from Windows XP to 11. */
#define SAFELY_REMOVE       L"rundll32.exe shell32.dll,Control_RunDLL hotplug.dll"
#define TIME_UNKNOWN        ((DWORD)-1)

/* ---- In words ---- */

static BOOL GetTouchText(WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, Str_Load(IDS_STATUS_TOUCH));
    return g_sysint.HasTouch();
}

static BOOL GetDrivesText(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szNames[128];
    DWORD dwDrives = g_sysint.GetRemovableDrives();

    if (dwDrives == 0)
        return FALSE;

    Drives_GetNames(dwDrives, szNames, ARRAYSIZE(szNames));
    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_STATUS_DRIVES), szNames);
    return TRUE;
}

static BOOL GetVolumeText(WCHAR *pszOut, UINT cchOut)
{
    VOLUME volume;

    /* It is told all the same: this is when the sound settings are needed most. */
    if (!g_sysint.PressVolumeKey(VOLUME_ASK, &volume))
    {
        Str_Copy(pszOut, cchOut, Str_Load(IDS_STATUS_NOSOUND));
        return TRUE;
    }

    wnsprintfW(pszOut, (int)cchOut, Str_Load(volume.fMuted ? IDS_STATUS_MUTED : IDS_STATUS_VOLUME), volume.uPercent);
    return TRUE;
}

static BOOL GetNetworkText(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[128];
    int nState = g_sysint.GetNetwork(szName, ARRAYSIZE(szName));

    if (nState == NETWORK_NONE)
        Str_Copy(pszOut, cchOut, Str_Load(IDS_STATUS_NONETWORK));
    else
        wnsprintfW(pszOut, (int)cchOut, Str_Load(nState == NETWORK_LOCAL ? IDS_STATUS_LOCAL : IDS_STATUS_NETWORK),
            szName[0] != L'\0' ? szName : Str_Load(IDS_STATUS_CONNECTED));
    return TRUE;
}

static BOOL GetBatteryText(WCHAR *pszOut, UINT cchOut)
{
    SYSTEM_POWER_STATUS sps;
    WCHAR szMore[64] = L"";
    DWORD cMinutes;

    if (!g_sysint.GetPower(&sps) || (sps.BatteryFlag & BATTERY_NONE) || sps.BatteryLifePercent == PERCENT_UNKNOWN)
        return FALSE;

    cMinutes = sps.BatteryLifeTime / 60;
    if (sps.BatteryFlag & BATTERY_CHARGING)
        Str_Copy(szMore, ARRAYSIZE(szMore), Str_Load(IDS_STATUS_CHARGING));
    else if (sps.ACLineStatus == 1)
        Str_Copy(szMore, ARRAYSIZE(szMore), Str_Load(IDS_STATUS_PLUGGEDIN));
    else if (sps.BatteryLifeTime != TIME_UNKNOWN)
        wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(IDS_STATUS_LEFT), cMinutes / 60, cMinutes % 60);

    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_STATUS_BATTERY), sps.BatteryLifePercent);
    if (szMore[0] != L'\0')
    {
        Str_Cat(pszOut, cchOut, L", ");
        Str_Cat(pszOut, cchOut, szMore);
    }
    return TRUE;
}

void Status_GetTime(WCHAR *pszOut, UINT cchOut)
{
    if (GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, NULL, NULL, pszOut, (int)cchOut) == 0)
        pszOut[0] = L'\0';
}

static BOOL GetClockText(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szDate[128];

    Status_GetTime(pszOut, cchOut);
    if (GetDateFormatW(LOCALE_USER_DEFAULT, DATE_LONGDATE, NULL, NULL, szDate, ARRAYSIZE(szDate)) != 0)
    {
        Str_Cat(pszOut, cchOut, L", ");
        Str_Cat(pszOut, cchOut, szDate);
    }
    return TRUE;
}

BOOL Status_GetText(int nWhat, WCHAR *pszOut, UINT cchOut)
{
    switch (nWhat)
    {
    case STATUS_TOUCH:   return GetTouchText(pszOut, cchOut);
    case STATUS_DRIVES:  return GetDrivesText(pszOut, cchOut);
    case STATUS_VOLUME:  return GetVolumeText(pszOut, cchOut);
    case STATUS_NETWORK: return GetNetworkText(pszOut, cchOut);
    case STATUS_BATTERY: return GetBatteryText(pszOut, cchOut);
    case STATUS_CLOCK:   return GetClockText(pszOut, cchOut);
    }

    return FALSE;
}

/* ---- What opens ---- */

/* The page of Settings is for a Windows that can open it without Explorer. */
static const struct {
    const WCHAR *pszCommand;
    const WCHAR *pszPage;
    const WCHAR *pszMore;
} c_aOpens[STATUS_COUNT] = {
    { NULL,                         NULL,                   L"osk.exe" },
    { SAFELY_REMOVE,                NULL,                   SAFELY_REMOVE },
    { NULL,                         NULL,                   NULL },     /* OpenVolume */
    { L"control.exe ncpa.cpl",      L"ms-settings:network-status", L"control.exe ncpa.cpl" },
    { L"control.exe powercfg.cpl",  NULL,                   L"control.exe powercfg.cpl" },
    { L"control.exe timedate.cpl",  NULL,                   L"control.exe timedate.cpl" },
};

static void StartOrOpen(int nWhat)
{
    if (c_aOpens[nWhat].pszPage != NULL && g_sysint.HasAppHost())
        AppWatch_Open(c_aOpens[nWhat].pszPage);
    else
        g_sysint.StartCommand(c_aOpens[nWhat].pszCommand);
}

enum { NETMENU_LIST = 1, NETMENU_SETTINGS, NETMENU_CONNECTIONS };

/* FALSE if nothing was chosen. */
static BOOL OpenFromMenu(BOOL fWifi)
{
    HMENU hMenu = CreatePopupMenu();
    UINT nChoice;

    if (hMenu == NULL)
        return FALSE;

    if (fWifi)
        AppendMenuW(hMenu, MF_STRING, NETMENU_LIST, Str_Load(IDS_NETMENU_LIST));
    if (g_sysint.HasAppHost())
        AppendMenuW(hMenu, MF_STRING, NETMENU_SETTINGS, Str_Load(IDS_NETMENU_SETTINGS));
    AppendMenuW(hMenu, MF_STRING, NETMENU_CONNECTIONS, Str_Load(IDS_NETMENU_CONNECTIONS));

    nChoice = g_sysint.AskMenu(hMenu, GetActiveWindow());
    DestroyMenu(hMenu);

    if (nChoice == NETMENU_LIST)
        PostMessageW(g_hwndFrame, WM_OPENWIFI, 0, 0);
    else if (nChoice == NETMENU_SETTINGS)
        StartOrOpen(STATUS_NETWORK);
    else if (nChoice == NETMENU_CONNECTIONS)
        g_sysint.StartCommand(c_aOpens[STATUS_NETWORK].pszMore);
    return nChoice != 0;
}

static BOOL OpenNetwork(void)
{
    BOOL fWifi = g_settings.nNetworkOpens != NETWORKOPENS_CONNECTIONS && g_sysint.wifi.IsThere();

    if (g_settings.nNetworkOpens == NETWORKOPENS_MENU)
        return OpenFromMenu(fWifi);

    if (g_settings.nNetworkOpens == NETWORKOPENS_CONNECTIONS)
        g_sysint.StartCommand(c_aOpens[STATUS_NETWORK].pszMore);
    else if (fWifi)
        PostMessageW(g_hwndFrame, WM_OPENWIFI, 0, 0);
    else
        StartOrOpen(STATUS_NETWORK);
    return TRUE;
}

static void StartMixer(void)
{
    g_sysint.StartCommand(Windows_IsAtLeast(6, 0) ? L"sndvol.exe" : L"sndvol32.exe");
}

/* Up to Windows XP the first page is another one; the number is that of the page with the sound devices. */
static void StartSound(void)
{
    g_sysint.StartCommand(Windows_IsAtLeast(6, 0) ? L"control.exe mmsys.cpl" :
        Windows_IsAtLeast(5, 1) ? L"control.exe mmsys.cpl,,2" : L"control.exe mmsys.cpl,,1");
}

/* One of VOLUMEOPENS_*, but for the menu. */
static void StartForVolume(int nWhich)
{
    if (nWhich == VOLUMEOPENS_SOUND)
        StartSound();
    else if (nWhich == VOLUMEOPENS_SETTINGS && g_sysint.HasAppHost())
        AppWatch_Open(L"ms-settings:apps-volume");
    else
        StartMixer();
}

/* FALSE if nothing was chosen. */
static BOOL OpenVolumeMenu(void)
{
    HMENU hMenu = CreatePopupMenu();
    UINT nChoice, i;

    if (hMenu == NULL)
        return FALSE;

    for (i = 0; i < VOLUMEOPENS_MENU; i++)
    {
        if (i != VOLUMEOPENS_SETTINGS || g_sysint.HasAppHost())
            AppendMenuW(hMenu, MF_STRING, i + 1, Str_Load(IDS_VOLMENU_MIXER + i));
    }

    nChoice = g_sysint.AskMenu(hMenu, GetActiveWindow());
    DestroyMenu(hMenu);

    if (nChoice != 0)
        StartForVolume((int)nChoice - 1);
    return nChoice != 0;
}

static BOOL OpenVolume(BOOL fMore)
{
    VOLUME volume;

    /* No device, no mixer. */
    if (!g_sysint.PressVolumeKey(VOLUME_ASK, &volume))
        StartSound();
    else if (fMore)
        StartForVolume(g_settings.nVolumeOpens == VOLUMEOPENS_SOUND ? VOLUMEOPENS_MIXER : VOLUMEOPENS_SOUND);
    else if (g_settings.nVolumeOpens == VOLUMEOPENS_MENU)
        return OpenVolumeMenu();
    else
        StartForVolume(g_settings.nVolumeOpens);
    return TRUE;
}

BOOL Status_Open(int nWhat, BOOL fMore)
{
    if (nWhat < 0 || nWhat >= STATUS_COUNT)
        return TRUE;

    if (nWhat == STATUS_VOLUME)
        return OpenVolume(fMore);

    if (fMore)
        g_sysint.StartCommand(c_aOpens[nWhat].pszMore);
    else if (nWhat == STATUS_NETWORK)
        return OpenNetwork();
    else if (nWhat == STATUS_TOUCH)
        g_sysint.OpenInputPanel(INPUTPANEL_KEYBOARD);
    else
        StartOrOpen(nWhat);
    return TRUE;
}
