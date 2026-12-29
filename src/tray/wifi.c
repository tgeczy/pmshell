/*
 * WIFI.C
 *   Wireless networks, through the WLAN functions of Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "wifi.h"
#include "util.h"

#include <wlanapi.h>

#define PROFILE_CCH     2048

/* Newer than some of the headers. */
#define AUTH_WPA3_SAE   9
#define AUTH_OWE        10

static const char *const c_apszNames[] = {
    "WlanOpenHandle", "WlanCloseHandle", "WlanEnumInterfaces", "WlanFreeMemory", "WlanScan",
    "WlanGetAvailableNetworkList", "WlanSetProfile", "WlanDeleteProfile", "WlanConnect", "WlanDisconnect",
    "WlanRegisterNotification", "WlanGetProfile"
};

static union {
    FARPROC apfn[ARRAYSIZE(c_apszNames)];
    struct {
        DWORD (WINAPI *Open)(DWORD dwVersion, void *pv, DWORD *pdwVersion, HANDLE *ph);
        DWORD (WINAPI *Close)(HANDLE h, void *pv);
        DWORD (WINAPI *GetCards)(HANDLE h, void *pv, WLAN_INTERFACE_INFO_LIST **pp);
        void  (WINAPI *Free)(void *pv);
        DWORD (WINAPI *Scan)(HANDLE h, const GUID *pg, const DOT11_SSID *ps, const void *pvData, void *pv);
        DWORD (WINAPI *GetNets)(HANDLE h, const GUID *pg, DWORD f, void *pv, WLAN_AVAILABLE_NETWORK_LIST **pp);
        DWORD (WINAPI *SetProfile)(HANDLE h, const GUID *pg, DWORD f, const WCHAR *pszXml, const WCHAR *pszRights,
            BOOL fOverwrite, void *pv, DWORD *pdwReason);
        DWORD (WINAPI *DeleteProfile)(HANDLE h, const GUID *pg, const WCHAR *pszName, void *pv);
        DWORD (WINAPI *Connect)(HANDLE h, const GUID *pg, const WLAN_CONNECTION_PARAMETERS *pp, void *pv);
        DWORD (WINAPI *Disconnect)(HANDLE h, const GUID *pg, void *pv);
        DWORD (WINAPI *Notify)(HANDLE h, DWORD dwSource, BOOL fIgnoreSame, WLAN_NOTIFICATION_CALLBACK pfn,
            void *pvContext, void *pv, DWORD *pdwBefore);
        DWORD (WINAPI *GetProfile)(HANDLE h, const GUID *pg, const WCHAR *pszName, void *pv, WCHAR **ppszXml,
            DWORD *pf, DWORD *pdwAccess);
    } fn;
} s_wlan;

static HANDLE s_hWlan;
static GUID   s_guidCard;
static HWND   s_hwndTold;
static WCHAR  s_szNew[256];         /* the profile made for the network that is being joined; "" if it was there */
static WCHAR *s_pszBefore;          /* the profile that a new password has replaced, as Windows gave it, or NULL */
static DWORD  s_fBefore;
static volatile LONG s_fJoining;

static BOOL Load(void)
{
    static BOOL s_fLoaded;
    HMODULE hmod;
    UINT i;

    if (s_fLoaded)
        return TRUE;

    hmod = LoadLibraryW(L"wlanapi.dll");
    if (hmod == NULL)
        return FALSE;

    for (i = 0; i < ARRAYSIZE(c_apszNames); i++)
    {
        s_wlan.apfn[i] = GetProcAddress(hmod, c_apszNames[i]);
        if (s_wlan.apfn[i] == NULL)
            return FALSE;
    }

    s_fLoaded = TRUE;
    return TRUE;
}

/* Those that a wrong password gives, on one kind of network or another. */
static BOOL IsAboutPassword(DWORD dwReason)
{
    return (dwReason >= WLAN_REASON_CODE_MSMSEC_BASE && dwReason <= WLAN_REASON_CODE_MSMSEC_MAX) ||
        dwReason == WLAN_REASON_CODE_ASSOCIATION_FAILURE || dwReason == WLAN_REASON_CODE_ASSOCIATION_TIMEOUT;
}

/* On a thread of Windows: only passes it on. */
static VOID WINAPI OnNotification(WLAN_NOTIFICATION_DATA *pData, VOID *pvContext)
{
    const WLAN_CONNECTION_NOTIFICATION_DATA *pc = pData->pData;
    HWND hwndTold = pvContext;

    if (pData->NotificationSource != WLAN_NOTIFICATION_SOURCE_ACM)
        return;

    switch (pData->NotificationCode)
    {
    case wlan_notification_acm_scan_complete:
    case wlan_notification_acm_scan_fail:
        PostMessageW(hwndTold, WM_WIFI, WIFI_LOOKED, 0);
        break;

    case wlan_notification_acm_connection_complete:
        if (!InterlockedExchange(&s_fJoining, FALSE))
            PostMessageW(hwndTold, WM_WIFI, WIFI_CHANGED, 0);
        else if (pc != NULL && pData->dwDataSize >= sizeof(*pc) && pc->wlanReasonCode != WLAN_REASON_CODE_SUCCESS)
            PostMessageW(hwndTold, WM_WIFI, WIFI_REFUSED, IsAboutPassword(pc->wlanReasonCode));
        else
            PostMessageW(hwndTold, WM_WIFI, WIFI_JOINED, 0);
        break;

    case wlan_notification_acm_disconnected:
        if (!s_fJoining)
            PostMessageW(hwndTold, WM_WIFI, WIFI_CHANGED, 0);
        break;
    }
}

static BOOL Open(HANDLE *ph, GUID *pguidCard)
{
    WLAN_INTERFACE_INFO_LIST *pCards = NULL;
    DWORD dwVersion;
    BOOL fCard = FALSE;

    /* Version 1 is that of Windows XP. */
    if (!Load() || s_wlan.fn.Open(Windows_IsAtLeast(6, 0) ? 2 : 1, NULL, &dwVersion, ph) != ERROR_SUCCESS)
        return FALSE;

    if (s_wlan.fn.GetCards(*ph, NULL, &pCards) == ERROR_SUCCESS)
    {
        fCard = pCards->dwNumberOfItems > 0;
        if (fCard)
            *pguidCard = pCards->InterfaceInfo[0].InterfaceGuid;
        s_wlan.fn.Free(pCards);
    }

    if (!fCard)
        s_wlan.fn.Close(*ph, NULL);
    return fCard;
}

BOOL Wifi_IsThere(void)
{
    HANDLE h;
    GUID guid;

    if (!Open(&h, &guid))
        return FALSE;

    s_wlan.fn.Close(h, NULL);
    return TRUE;
}

BOOL Wifi_Begin(HWND hwndTold)
{
    HANDLE h;

    if (s_hWlan != NULL || !Open(&h, &s_guidCard))
        return FALSE;

    s_hWlan = h;
    s_hwndTold = hwndTold;
    s_wlan.fn.Notify(h, WLAN_NOTIFICATION_SOURCE_ACM, FALSE, OnNotification, hwndTold, NULL, NULL);
    return TRUE;
}

static void ForgetBefore(void)
{
    if (s_pszBefore != NULL)
        s_wlan.fn.Free(s_pszBefore);
    s_pszBefore = NULL;
}

/* The key in it is encrypted, but on Windows XP. */
static void KeepBefore(const WCHAR *pszProfile)
{
    ForgetBefore();
    s_fBefore = 0;
    if (s_wlan.fn.GetProfile(s_hWlan, &s_guidCard, pszProfile, NULL, &s_pszBefore,
        Windows_IsAtLeast(6, 0) ? &s_fBefore : NULL, NULL) != ERROR_SUCCESS)
        s_pszBefore = NULL;
}

void Wifi_End(void)
{
    ForgetBefore();
    if (s_hWlan != NULL)
        s_wlan.fn.Close(s_hWlan, NULL);
    s_hWlan = NULL;
    s_hwndTold = NULL;
    s_szNew[0] = L'\0';
    s_fJoining = FALSE;
}

void Wifi_Look(void)
{
    if (s_hWlan == NULL || s_wlan.fn.Scan(s_hWlan, &s_guidCard, NULL, NULL, NULL) != ERROR_SUCCESS)
        PostMessageW(s_hwndTold, WM_WIFI, WIFI_LOOKED, 0);
}

static const WCHAR *GetCipherName(const WIFINET *pn)
{
    switch (pn->nCipher)
    {
    case DOT11_CIPHER_ALGO_NONE:   return L"none";
    case DOT11_CIPHER_ALGO_TKIP:   return L"TKIP";
    case DOT11_CIPHER_ALGO_WEP40:
    case DOT11_CIPHER_ALGO_WEP104:
    case DOT11_CIPHER_ALGO_WEP:    return L"WEP";
    }

    return L"AES";
}

static int GetAsks(const WLAN_AVAILABLE_NETWORK *pa)
{
    switch ((int)pa->dot11DefaultAuthAlgorithm)
    {
    case DOT11_AUTH_ALGO_80211_OPEN:
        return pa->bSecurityEnabled ? WIFI_ASKS_PASSWORD : WIFI_OPEN;

    case AUTH_OWE:
        return WIFI_OPEN;

    case DOT11_AUTH_ALGO_80211_SHARED_KEY:
    case DOT11_AUTH_ALGO_WPA_PSK:
    case DOT11_AUTH_ALGO_RSNA_PSK:
    case AUTH_WPA3_SAE:
        return WIFI_ASKS_PASSWORD;
    }

    return WIFI_ASKS_MORE;
}

/* Most names are UTF-8; an old router may have one in the code page of its country. */
static void GetName(WIFINET *pn)
{
    int cch = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)pn->abName, (int)pn->cbName,
        pn->szName, ARRAYSIZE(pn->szName) - 1);

    if (cch == 0)
        cch = MultiByteToWideChar(CP_ACP, 0, (const char *)pn->abName, (int)pn->cbName,
            pn->szName, ARRAYSIZE(pn->szName) - 1);
    pn->szName[cch] = L'\0';
}

static BOOL IsBefore(const WIFINET *p1, const WIFINET *p2)
{
    if (p1->fJoined != p2->fJoined)
        return p1->fJoined;
    return p1->uSignal > p2->uSignal;
}

static BOOL IsSameName(const WIFINET *p1, const WIFINET *p2)
{
    UINT i;

    for (i = 0; i < p1->cbName && p1->cbName == p2->cbName && p1->abName[i] == p2->abName[i]; i++)
        ;
    return p1->cbName == p2->cbName && i == p1->cbName;
}

/* Windows lists a known network twice, with its profile and without; the first is the one to join. */
static UINT Add(WIFINET *pNets, UINT cNets, const WIFINET *pn)
{
    UINT i;

    for (i = 0; i < cNets; i++)
    {
        if (!IsSameName(&pNets[i], pn))
            continue;
        if (pNets[i].szProfile[0] == L'\0' && pn->szProfile[0] == L'\0' && pNets[i].nAsks != pn->nAsks)
            continue;

        if (pNets[i].szProfile[0] == L'\0' && (pn->szProfile[0] != L'\0' || pn->uSignal > pNets[i].uSignal))
            pNets[i] = *pn;
        return cNets;
    }

    pNets[cNets] = *pn;
    return cNets + 1;
}

static void Sort(WIFINET *pNets, UINT cNets)
{
    WIFINET net;
    UINT i;
    UINT j;

    for (i = 1; i < cNets; i++)
    {
        net = pNets[i];
        for (j = i; j > 0 && IsBefore(&net, &pNets[j - 1]); j--)
            pNets[j] = pNets[j - 1];
        pNets[j] = net;
    }
}

WIFINET *Wifi_List(UINT *pcNets, BOOL *pfDenied)
{
    WLAN_AVAILABLE_NETWORK_LIST *pList = NULL;
    const WLAN_AVAILABLE_NETWORK *pa;
    WIFINET *pNets;
    WIFINET net;
    DWORD dwError = ERROR_INVALID_HANDLE;
    UINT i;

    *pcNets = 0;
    if (s_hWlan != NULL)
        dwError = s_wlan.fn.GetNets(s_hWlan, &s_guidCard, 0, NULL, &pList);
    *pfDenied = dwError == ERROR_ACCESS_DENIED;
    if (dwError != ERROR_SUCCESS)
        return NULL;

    pNets = Mem_Alloc((pList->dwNumberOfItems + 1) * sizeof(*pNets));
    for (i = 0; pNets != NULL && i < pList->dwNumberOfItems; i++)
    {
        pa = &pList->Network[i];
        ZeroMemory(&net, sizeof(net));
        net.cbName = min(pa->dot11Ssid.uSSIDLength, sizeof(net.abName));
        CopyMemory(net.abName, pa->dot11Ssid.ucSSID, net.cbName);
        GetName(&net);

        /* One that hides its name. */
        if (net.szName[0] == L'\0')
            continue;

        if (pa->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
            Str_Copy(net.szProfile, ARRAYSIZE(net.szProfile), pa->strProfileName);
        net.fJoined = (pa->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) != 0;
        net.nAsks = GetAsks(pa);
        net.nAuth = (int)pa->dot11DefaultAuthAlgorithm;
        net.nCipher = (int)pa->dot11DefaultCipherAlgorithm;
        net.uSignal = pa->wlanSignalQuality;
        net.fOldKey = lstrcmpW(GetCipherName(&net), L"WEP") == 0;
        *pcNets = Add(pNets, *pcNets, &net);
    }

    s_wlan.fn.Free(pList);
    if (pNets != NULL)
        Sort(pNets, *pcNets);
    return pNets;
}

/* ---- Joining ---- */

/* What would end the text in XML goes in as a number. */
static void CatText(WCHAR *pszOut, UINT cchOut, const WCHAR *psz)
{
    WCHAR szOne[12];

    for (; *psz != L'\0'; psz++)
    {
        wnsprintfW(szOne, ARRAYSIZE(szOne), StrChrW(L"&<>\"'", *psz) != NULL ? L"&#%u;" : L"%c", *psz);
        Str_Cat(pszOut, cchOut, szOne);
    }
}

static void CatHex(WCHAR *pszOut, UINT cchOut, const BYTE *pb, UINT cb)
{
    WCHAR szOne[4];

    for (; cb > 0; cb--, pb++)
    {
        wnsprintfW(szOne, ARRAYSIZE(szOne), L"%02X", *pb);
        Str_Cat(pszOut, cchOut, szOne);
    }
}

static const WCHAR *GetAuthName(const WIFINET *pn)
{
    switch (pn->nAuth)
    {
    case DOT11_AUTH_ALGO_80211_SHARED_KEY: return L"shared";
    case DOT11_AUTH_ALGO_WPA_PSK:          return L"WPAPSK";
    case DOT11_AUTH_ALGO_RSNA_PSK:         return L"WPA2PSK";
    case AUTH_WPA3_SAE:                    return L"WPA3SAE";
    case AUTH_OWE:                         return L"OWE";
    }

    return L"open";
}

BOOL Wifi_MakeProfile(const WIFINET *pn, const WCHAR *pszPassword, WCHAR *pszOut, UINT cchOut)
{
    static const WCHAR c_szEnd[] = L"</security></MSM></WLANProfile>";
    BOOL fKey;

    Str_Copy(pszOut, cchOut, L"<?xml version=\"1.0\"?>"
        L"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\"><name>");
    CatText(pszOut, cchOut, pn->szName);
    Str_Cat(pszOut, cchOut, L"</name><SSIDConfig><SSID><hex>");
    CatHex(pszOut, cchOut, pn->abName, pn->cbName);
    Str_Cat(pszOut, cchOut, L"</hex></SSID></SSIDConfig><connectionType>ESS</connectionType>"
        L"<connectionMode>auto</connectionMode><MSM><security><authEncryption><authentication>");
    Str_Cat(pszOut, cchOut, GetAuthName(pn));
    Str_Cat(pszOut, cchOut, L"</authentication><encryption>");
    Str_Cat(pszOut, cchOut, GetCipherName(pn));
    Str_Cat(pszOut, cchOut, L"</encryption><useOneX>false</useOneX></authEncryption>");

    if (pszPassword != NULL && pszPassword[0] != L'\0')
    {
        /* 64 digits are the key itself, and so is that of the oldest kind. */
        fKey = lstrcmpW(GetCipherName(pn), L"WEP") == 0 || lstrlenW(pszPassword) == 64;
        Str_Cat(pszOut, cchOut, fKey ? L"<sharedKey><keyType>networkKey" : L"<sharedKey><keyType>passPhrase");
        Str_Cat(pszOut, cchOut, L"</keyType><protected>false</protected><keyMaterial>");
        CatText(pszOut, cchOut, pszPassword);
        Str_Cat(pszOut, cchOut, L"</keyMaterial></sharedKey>");
    }

    Str_Cat(pszOut, cchOut, c_szEnd);

    /* Cut short it does not end as it should. */
    return lstrlenW(pszOut) >= (int)ARRAYSIZE(c_szEnd) &&
        lstrcmpW(pszOut + lstrlenW(pszOut) - (ARRAYSIZE(c_szEnd) - 1), c_szEnd) == 0;
}

static BOOL AddProfile(const WIFINET *pn, const WCHAR *pszPassword)
{
    WCHAR *pszXml = Mem_Alloc(PROFILE_CCH * sizeof(WCHAR));
    DWORD dwReason;
    BOOL fAdded;

    if (pszXml == NULL)
        return FALSE;

    fAdded = Wifi_MakeProfile(pn, pszPassword, pszXml, PROFILE_CCH) &&
        s_wlan.fn.SetProfile(s_hWlan, &s_guidCard, 0, pszXml, NULL, TRUE, NULL, &dwReason) == ERROR_SUCCESS;
    SecureZeroMemory(pszXml, PROFILE_CCH * sizeof(WCHAR));
    Mem_Free(pszXml);
    return fAdded;
}

BOOL Wifi_Join(const WIFINET *pn, const WCHAR *pszPassword)
{
    WLAN_CONNECTION_PARAMETERS params;
    BOOL fNew = pn->szProfile[0] == L'\0' || pszPassword != NULL;

    if (s_hWlan == NULL)
        return FALSE;

    ForgetBefore();
    if (pn->szProfile[0] != L'\0' && pszPassword != NULL)
        KeepBefore(pn->szProfile);
    if (fNew && (pn->nAsks == WIFI_ASKS_MORE || !AddProfile(pn, pszPassword)))
        return FALSE;

    ZeroMemory(&params, sizeof(params));
    params.wlanConnectionMode = wlan_connection_mode_profile;
    params.strProfile = fNew ? pn->szName : pn->szProfile;
    params.dot11BssType = dot11_BSS_type_infrastructure;

    Str_Copy(s_szNew, ARRAYSIZE(s_szNew), pn->szProfile[0] == L'\0' ? pn->szName : L"");
    InterlockedExchange(&s_fJoining, TRUE);
    if (s_wlan.fn.Connect(s_hWlan, &s_guidCard, &params, NULL) == ERROR_SUCCESS)
        return TRUE;

    InterlockedExchange(&s_fJoining, FALSE);
    Wifi_DropNew();
    return FALSE;
}

/* Else Windows would go on trying with the wrong password. */
void Wifi_DropNew(void)
{
    DWORD dwReason;

    /* The one that was there comes back: it may well have worked. */
    if (s_hWlan != NULL && s_pszBefore != NULL)
        s_wlan.fn.SetProfile(s_hWlan, &s_guidCard, s_fBefore & WLAN_PROFILE_USER, s_pszBefore, NULL, TRUE, NULL,
            &dwReason);
    ForgetBefore();

    if (s_hWlan != NULL && s_szNew[0] != L'\0')
        s_wlan.fn.DeleteProfile(s_hWlan, &s_guidCard, s_szNew, NULL);
    s_szNew[0] = L'\0';
}

BOOL Wifi_Leave(void)
{
    return s_hWlan != NULL && s_wlan.fn.Disconnect(s_hWlan, &s_guidCard, NULL) == ERROR_SUCCESS;
}

BOOL Wifi_Forget(const WIFINET *pn)
{
    return s_hWlan != NULL && pn->szProfile[0] != L'\0' &&
        s_wlan.fn.DeleteProfile(s_hWlan, &s_guidCard, pn->szProfile, NULL) == ERROR_SUCCESS;
}
