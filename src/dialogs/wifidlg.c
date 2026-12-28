/*
 * WIFIDLG.C
 *   The list of wireless networks.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "wifidlg.h"
#include "a11y.h"
#include "appwatch.h"
#include "sysint.h"
#include "util.h"
#include "wifi.h"

#define TIMER_JOIN      1
#define JOIN_WITHIN     40000   /* Windows says how it ended; if it ever does not, this does */

static HWND     s_hwndDlg;
static WIFINET *s_pNets;
static UINT     s_cNets;
static BOOL     s_fDenied;
static BOOL     s_fJoining;
static WCHAR    s_szJoining[64];

static const WIFINET *GetChosen(HWND hwndDlg)
{
    int i = ListBox_GetCurSel(GetDlgItem(hwndDlg, IDC_WIFILIST));

    return i >= 0 && (UINT)i < s_cNets ? &s_pNets[i] : NULL;
}

/* pszName: what stands for %s. A screen reader reads it out. */
static void Say(HWND hwndDlg, UINT ids, const WCHAR *pszName)
{
    WCHAR szText[256];

    wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(ids), pszName);
    SetDlgItemTextW(hwndDlg, IDC_WIFISTATUS, szText);
    A11y_AnnounceStatus(GetDlgItem(hwndDlg, IDC_WIFISTATUS));
}

static void SayCount(HWND hwndDlg)
{
    WCHAR szText[64];

    wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_WIFI_FOUND), s_cNets);
    SetDlgItemTextW(hwndDlg, IDC_WIFISTATUS, szText);
    A11y_AnnounceStatus(GetDlgItem(hwndDlg, IDC_WIFISTATUS));
}

static BOOL NeedsPassword(const WIFINET *pn)
{
    return pn != NULL && pn->nAsks == WIFI_ASKS_PASSWORD && !pn->fJoined;
}

/* What can be done with the chosen one. The password is asked for a known one too: it may have changed. */
static void ShowChosen(HWND hwndDlg)
{
    const WIFINET *pn = GetChosen(hwndDlg);
    BOOL fPassword = NeedsPassword(pn);

    SetDlgItemTextW(hwndDlg, IDC_WIFIPASSWORD, L"");
    EnableWindow(GetDlgItem(hwndDlg, IDC_WIFIPASSWORD), fPassword);
    EnableWindow(GetDlgItem(hwndDlg, IDC_WIFISHOWIT), fPassword);
    EnableWindow(GetDlgItem(hwndDlg, IDC_WIFIFORGET), pn != NULL && pn->szProfile[0] != L'\0');
    SetDlgItemTextW(hwndDlg, IDC_WIFIPASSWORDLABEL,
        Str_Load(pn != NULL && pn->szProfile[0] != L'\0' ? IDS_WIFI_NEWPASSWORD : IDS_WIFI_PASSWORD));
    SetDlgItemTextW(hwndDlg, IDOK, Str_Load(pn != NULL && pn->fJoined ? IDS_WIFI_LEAVE :
        s_fDenied ? IDS_WIFI_ALLOW : IDS_WIFI_JOIN));
}

static void AddNet(HWND hwndList, const WIFINET *pn)
{
    WCHAR szEntry[200];
    UINT ids = pn->fJoined ? IDS_WIFI_ISJOINED : pn->szProfile[0] != L'\0' ? IDS_WIFI_ISKNOWN :
        pn->nAsks == WIFI_OPEN ? IDS_WIFI_ISOPEN :
        pn->nAsks == WIFI_ASKS_MORE ? IDS_WIFI_ISWORK : IDS_WIFI_ISLOCKED;

    wnsprintfW(szEntry, ARRAYSIZE(szEntry), Str_Load(ids), pn->szName, pn->uSignal);
    ListBox_AddString(hwndList, szEntry);
}

/* The chosen one stays chosen, wherever it is now. What is being typed for it stays too. */
static void Fill(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WIFILIST);
    const WIFINET *pn = GetChosen(hwndDlg);
    WIFINET was;
    BOOL fSame = FALSE;
    int iChosen = 0;
    UINT i;

    ZeroMemory(&was, sizeof(was));
    if (pn != NULL)
        was = *pn;

    Mem_Free(s_pNets);
    s_pNets = g_sysint.wifi.List(&s_cNets, &s_fDenied);
    if (s_pNets == NULL)
        s_cNets = 0;

    SendMessageW(hwndList, WM_SETREDRAW, FALSE, 0);
    ListBox_ResetContent(hwndList);
    for (i = 0; i < s_cNets; i++)
    {
        AddNet(hwndList, &s_pNets[i]);
        if (lstrcmpW(s_pNets[i].szName, was.szName) == 0 && (!fSame || s_pNets[i].nAsks == was.nAsks))
        {
            fSame = s_pNets[i].nAsks == was.nAsks && s_pNets[i].fJoined == was.fJoined;
            iChosen = (int)i;
        }
    }
    if (s_cNets == 0)
        ListBox_AddString(hwndList, Str_Load(s_fDenied ? IDS_WIFI_DENIED : IDS_WIFI_NONE));

    SendMessageW(hwndList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hwndList, NULL, TRUE);
    ListBox_SetCurSel(hwndList, iChosen);
    if (!fSame)
        ShowChosen(hwndDlg);
}

static void EndJoining(HWND hwndDlg)
{
    KillTimer(hwndDlg, TIMER_JOIN);
    s_fJoining = FALSE;
}

static void OnRefused(HWND hwndDlg, BOOL fPassword)
{
    HWND hwndPassword = GetDlgItem(hwndDlg, IDC_WIFIPASSWORD);

    if (!s_fJoining)
        return;

    EndJoining(hwndDlg);
    g_sysint.wifi.DropNew();
    Fill(hwndDlg);
    Say(hwndDlg, fPassword ? IDS_WIFI_WRONG : IDS_WIFI_FAILED, s_szJoining);

    if (fPassword && IsWindowEnabled(hwndPassword))
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndPassword, TRUE);
}

static void OnJoined(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WIFILIST);

    if (!s_fJoining)
        return;

    /* The box of the password goes away: not with the keyboard on it. */
    EndJoining(hwndDlg);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    Fill(hwndDlg);
    Say(hwndDlg, IDS_WIFI_JOINED, s_szJoining);
}

static void OnWifi(HWND hwndDlg, WPARAM wWhat, BOOL fPassword)
{
    switch (wWhat)
    {
    case WIFI_LOOKED:
        if (!s_fJoining)
        {
            Fill(hwndDlg);
            SayCount(hwndDlg);
        }
        break;

    case WIFI_JOINED:
        OnJoined(hwndDlg);
        break;

    case WIFI_REFUSED:
        OnRefused(hwndDlg, fPassword);
        break;

    case WIFI_CHANGED:
        if (!s_fJoining)
            Fill(hwndDlg);
        break;
    }
}

static void OpenPage(HWND hwndDlg, const WCHAR *pszPage)
{
    if (g_sysint.HasAppHost())
        AppWatch_Open(pszPage);
    else
        g_sysint.StartCommand(L"control.exe ncpa.cpl");
    EndDialog(hwndDlg, 0);
}

static void Join(HWND hwndDlg, const WIFINET *pn)
{
    HWND hwndPassword = GetDlgItem(hwndDlg, IDC_WIFIPASSWORD);
    WCHAR szPassword[WIFI_PASSWORD];
    BOOL fKnown = pn->szProfile[0] != L'\0';
    BOOL fTried;

    /* A user name or a certificate: Windows asks for those itself. */
    if (pn->nAsks == WIFI_ASKS_MORE && !fKnown)
    {
        OpenPage(hwndDlg, L"ms-settings:network-wifi");
        return;
    }

    GetWindowTextW(hwndPassword, szPassword, ARRAYSIZE(szPassword));
    if (NeedsPassword(pn) && !fKnown && szPassword[0] == L'\0')
    {
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndPassword, TRUE);
        return;
    }

    Str_Copy(s_szJoining, ARRAYSIZE(s_szJoining), pn->szName);
    s_fJoining = TRUE;
    Say(hwndDlg, IDS_WIFI_JOINING, s_szJoining);
    fTried = g_sysint.wifi.Join(pn, szPassword[0] != L'\0' ? szPassword : NULL);
    SecureZeroMemory(szPassword, sizeof(szPassword));

    if (fTried)
        SetTimer(hwndDlg, TIMER_JOIN, JOIN_WITHIN, NULL);
    else
        OnRefused(hwndDlg, NeedsPassword(pn));
}

static void OnOk(HWND hwndDlg)
{
    const WIFINET *pn = GetChosen(hwndDlg);

    if (s_fJoining)
        return;

    if (pn == NULL && s_fDenied)
        OpenPage(hwndDlg, L"ms-settings:privacy-location");
    else if (pn != NULL && pn->fJoined)
        g_sysint.wifi.Leave();
    else if (pn != NULL)
        Join(hwndDlg, pn);
}

static void OnForget(HWND hwndDlg)
{
    const WIFINET *pn = GetChosen(hwndDlg);
    WCHAR szName[64];

    if (pn == NULL || s_fJoining)
        return;

    Str_Copy(szName, ARRAYSIZE(szName), pn->szName);
    if (!g_sysint.wifi.Forget(pn))
        return;

    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_WIFILIST), TRUE);
    Fill(hwndDlg);
    ShowChosen(hwndDlg);
    Say(hwndDlg, IDS_WIFI_FORGOTTEN, szName);
}

static void ShowPassword(HWND hwndDlg)
{
    HWND hwndPassword = GetDlgItem(hwndDlg, IDC_WIFIPASSWORD);

    Edit_SetPasswordChar(hwndPassword, IsDlgButtonChecked(hwndDlg, IDC_WIFISHOWIT) == BST_CHECKED ? 0 : L'*');
    InvalidateRect(hwndPassword, NULL, TRUE);
}

static void OnCommand(HWND hwndDlg, int nControl, int nCode)
{
    switch (nControl)
    {
    case IDC_WIFILIST:
        if (nCode == LBN_SELCHANGE)
            ShowChosen(hwndDlg);
        else if (nCode == LBN_DBLCLK)
            OnOk(hwndDlg);
        break;

    case IDC_WIFISHOWIT:
        ShowPassword(hwndDlg);
        break;

    case IDC_WIFIFORGET:
        OnForget(hwndDlg);
        break;

    case IDC_WIFILOOK:
        if (s_fJoining)
            break;
        Say(hwndDlg, IDS_WIFI_LOOKING, NULL);
        g_sysint.wifi.Look();
        break;

    case IDOK:
        OnOk(hwndDlg);
        break;

    case IDCANCEL:
        EndDialog(hwndDlg, 0);
        break;
    }
}

static INT_PTR CALLBACK WifiDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        s_hwndDlg = hwndDlg;
        Edit_LimitText(GetDlgItem(hwndDlg, IDC_WIFIPASSWORD), WIFI_PASSWORD - 1);
        g_sysint.wifi.Begin(hwndDlg);
        Fill(hwndDlg);
        ShowChosen(hwndDlg);
        SetDlgItemTextW(hwndDlg, IDC_WIFISTATUS, Str_Load(IDS_WIFI_LOOKING));
        g_sysint.wifi.Look();
        SetForegroundWindow(hwndDlg);
        return TRUE;

    case WM_WIFI:
        OnWifi(hwndDlg, wParam, (BOOL)lParam);
        return TRUE;

    case WM_TIMER:
        if (wParam == TIMER_JOIN)
            OnRefused(hwndDlg, FALSE);
        return TRUE;

    case WM_COMMAND:
        OnCommand(hwndDlg, LOWORD(wParam), HIWORD(wParam));
        return TRUE;

    case WM_DESTROY:
        s_hwndDlg = NULL;
        s_fJoining = FALSE;
        g_sysint.wifi.End();
        Mem_Free(s_pNets);
        s_pNets = NULL;
        s_cNets = 0;
        break;
    }

    return FALSE;
}

void WifiDlg_Show(void)
{
    if (s_hwndDlg != NULL)
        SetForegroundWindow(s_hwndDlg);
    else
        DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_WIFI), NULL, WifiDlgProc, 0);
}
