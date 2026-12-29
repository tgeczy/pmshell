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
#include "linelist.h"
#include "sysint.h"
#include "util.h"
#include "wifi.h"

#define TIMER_JOIN      1
#define SIGNAL_NEWS     15      /* percent */
#define PASSWORD_LEAST  8
#define JOIN_WITHIN     40000   /* Windows says how it ended; if it ever does not, this does */

static HWND     s_hwndDlg;
static WIFINET *s_pNets;
static UINT     s_cNets;
static BOOL     s_fDenied;
static BOOL     s_fFilling;
static BOOL     s_fJoining;
static WCHAR    s_szJoining[64];

static const int c_acxNets[LINE_COLUMNS] = { 100, 0, 0 };

/* The line of a network: the same as long as it has its name and asks for the same. Never 0. */
static DWORD_PTR GetId(const WIFINET *pn)
{
    DWORD dwId = (DWORD)pn->nAsks;
    const WCHAR *pch;

    for (pch = pn->szName; *pch != L'\0'; pch++)
        dwId = dwId * 31 + *pch;
    return dwId | 0x80000000;
}

static const WIFINET *GetChosen(HWND hwndDlg)
{
    DWORD_PTR id = LineList_GetChosen(GetDlgItem(hwndDlg, IDC_WIFILIST));
    UINT i;

    for (i = 0; i < s_cNets; i++)
    {
        if (GetId(&s_pNets[i]) == id)
            return &s_pNets[i];
    }

    return NULL;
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

static void AddNet(LINEFILL *pf, const WIFINET *pn)
{
    WCHAR szEntry[200];
    UINT ids = pn->fJoined ? IDS_WIFI_ISJOINED : pn->szProfile[0] != L'\0' ? IDS_WIFI_ISKNOWN :
        pn->nAsks == WIFI_OPEN ? IDS_WIFI_ISOPEN :
        pn->nAsks == WIFI_ASKS_MORE ? IDS_WIFI_ISWORK : IDS_WIFI_ISLOCKED;

    wnsprintfW(szEntry, ARRAYSIZE(szEntry), Str_Load(ids), pn->szName, pn->uSignal);
    LineList_Add(pf, GetId(pn), szEntry, NULL, NULL);
}

static BOOL IsAlike(const WIFINET *p1, const WIFINET *p2)
{
    return lstrcmpW(p1->szName, p2->szName) == 0 && p1->nAsks == p2->nAsks && p1->fJoined == p2->fJoined &&
        (p1->szProfile[0] != L'\0') == (p2->szProfile[0] != L'\0');
}

/* The same networks, in whatever order, and none much stronger or weaker than it was. */
static BOOL IsNothingNew(const WIFINET *pNew, UINT cNew)
{
    UINT i;
    UINT j;

    for (i = 0; i < cNew && cNew == s_cNets; i++)
    {
        for (j = 0; j < s_cNets && !IsAlike(&pNew[i], &s_pNets[j]); j++)
            ;
        if (j == s_cNets || max(pNew[i].uSignal, s_pNets[j].uSignal) - min(pNew[i].uSignal, s_pNets[j].uSignal) >=
            SIGNAL_NEWS)
            return FALSE;
    }

    return cNew > 0 && cNew == s_cNets;
}

/*
 * The chosen one stays chosen, wherever it is now, and is read again only
 * if there is more to say of it than another strength of the signal.
 * TRUE if what is chosen is not what it was: then ShowChosen is needed.
 */
static BOOL Fill(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WIFILIST);
    const WIFINET *pn = GetChosen(hwndDlg);
    WIFINET *pNew;
    WIFINET was;
    LINEFILL fill;
    UINT cNew;
    BOOL fSame = FALSE;
    UINT i;

    ZeroMemory(&was, sizeof(was));
    if (pn != NULL)
        was = *pn;

    pNew = g_sysint.wifi.List(&cNew, &s_fDenied);
    if (pNew == NULL)
        cNew = 0;
    if (pNew != NULL && IsNothingNew(pNew, cNew))
    {
        Mem_Free(pNew);
        return FALSE;
    }

    Mem_Free(s_pNets);
    s_pNets = pNew;
    s_cNets = cNew;
    for (i = 0; i < s_cNets && !fSame; i++)
        fSame = IsAlike(&s_pNets[i], &was);

    s_fFilling = TRUE;
    LineList_Begin(&fill, hwndList, fSame);
    for (i = 0; i < s_cNets; i++)
        AddNet(&fill, &s_pNets[i]);
    if (s_cNets == 0)
        LineList_Add(&fill, 0, Str_Load(s_fDenied ? IDS_WIFI_DENIED : IDS_WIFI_NONE), NULL, NULL);
    LineList_End(&fill);
    s_fFilling = FALSE;
    return !fSame;
}

/* When the news is not for the control with the keyboard on it. */
static void Refresh(HWND hwndDlg)
{
    if (Fill(hwndDlg))
    {
        LineList_TakeKeyboard(GetDlgItem(hwndDlg, IDC_WIFILIST));
        ShowChosen(hwndDlg);
    }
}

/* Filled before the keyboard goes there, it is read once; and only then may the password go away. */
static void GoToList(HWND hwndDlg)
{
    Fill(hwndDlg);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_WIFILIST), TRUE);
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
    Refresh(hwndDlg);
    Say(hwndDlg, fPassword ? IDS_WIFI_WRONG : IDS_WIFI_FAILED, s_szJoining);

    if (fPassword && IsWindowEnabled(hwndPassword))
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndPassword, TRUE);
}

static void OnJoined(HWND hwndDlg)
{
    if (!s_fJoining)
        return;

    EndJoining(hwndDlg);
    GoToList(hwndDlg);
    Say(hwndDlg, IDS_WIFI_JOINED, s_szJoining);
}

static void OnWifi(HWND hwndDlg, WPARAM wWhat, BOOL fPassword)
{
    switch (wWhat)
    {
    case WIFI_LOOKED:
        if (!s_fJoining)
        {
            Refresh(hwndDlg);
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
            Refresh(hwndDlg);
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

    /* Windows refuses a short one at once; there is nothing to wait for. The oldest networks have keys of five. */
    GetWindowTextW(hwndPassword, szPassword, ARRAYSIZE(szPassword));
    if (NeedsPassword(pn) && (szPassword[0] != L'\0' || !fKnown) &&
        lstrlenW(szPassword) < (pn->fOldKey ? 1 : PASSWORD_LEAST))
    {
        if (szPassword[0] != L'\0')
            Say(hwndDlg, IDS_WIFI_SHORT, NULL);
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndPassword, TRUE);
        return;
    }

    Str_Copy(s_szJoining, ARRAYSIZE(s_szJoining), pn->szName);
    s_fJoining = TRUE;
    fTried = g_sysint.wifi.Join(pn, szPassword[0] != L'\0' ? szPassword : NULL);
    SecureZeroMemory(szPassword, sizeof(szPassword));

    /* Only one of the two is said: a screen reader told twice at once reads the last text twice. */
    if (fTried)
    {
        Say(hwndDlg, IDS_WIFI_JOINING, s_szJoining);
        SetTimer(hwndDlg, TIMER_JOIN, JOIN_WITHIN, NULL);
    }
    else
    {
        OnRefused(hwndDlg, NeedsPassword(pn));
    }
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

    GoToList(hwndDlg);
    Say(hwndDlg, IDS_WIFI_FORGOTTEN, szName);
}

static void ShowPassword(HWND hwndDlg)
{
    HWND hwndPassword = GetDlgItem(hwndDlg, IDC_WIFIPASSWORD);

    Edit_SetPasswordChar(hwndPassword, IsDlgButtonChecked(hwndDlg, IDC_WIFISHOWIT) == BST_CHECKED ? 0 : L'*');
    InvalidateRect(hwndPassword, NULL, TRUE);
}

static void OnCommand(HWND hwndDlg, int nControl)
{
    switch (nControl)
    {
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
        LineList_Init(GetDlgItem(hwndDlg, IDC_WIFILIST), c_acxNets);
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

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->idFrom != IDC_WIFILIST)
            break;
        if (LineList_IsNewChoice((const NMHDR *)lParam) && !s_fFilling)
            ShowChosen(hwndDlg);
        else if (LineList_IsDoubleClick((const NMHDR *)lParam))
            OnOk(hwndDlg);
        break;

    case WM_COMMAND:
        OnCommand(hwndDlg, LOWORD(wParam));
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
