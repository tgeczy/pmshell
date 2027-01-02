/*
 * WORKSPACES.C
 *   Workspaces with a name.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "workspaces.h"
#include "dialogs.h"
#include "group.h"
#include "grouporder.h"
#include "search.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"
#include "workspacedlg.h"

#define TELL_MS     3000

static UINT s_nCurrent = WORKSPACE_DEFAULT;

void Workspaces_GetName(UINT n, WCHAR *pszOut, UINT cchOut)
{
    Settings_GetWorkspaceName(n, pszOut, cchOut);
    if (n == WORKSPACE_DEFAULT && pszOut[0] == L'\0')
        Str_Copy(pszOut, cchOut, Str_Load(IDS_WS_HOME));
}

static BOOL IsThere(UINT n)
{
    WCHAR szName[WORKSPACE_CCH];

    if (n < WORKSPACE_DEFAULT || n > WORKSPACES_MAX)
        return FALSE;
    Workspaces_GetName(n, szName, ARRAYSIZE(szName));
    return szName[0] != L'\0';
}

/* ---- Their places ---- */

static UINT s_anPlaces[WORKSPACES_MAX + 1];     /* which workspace each place has; 0 is not used */

/* Anything but each number once, with Home first, is not believed: then they stand as they were made. */
static void ReadPlaces(void)
{
    WCHAR szOrder[64];
    const WCHAR *psz = szOrder;
    BOOL afHas[WORKSPACES_MAX + 1];
    BOOL fGood = TRUE;
    UINT i;

    ZeroMemory(afHas, sizeof(afHas));
    Settings_GetWorkspaceOrder(szOrder, ARRAYSIZE(szOrder));
    for (i = 1; fGood && i <= WORKSPACES_MAX; i++)
    {
        int n = StrToIntW(psz);

        fGood = n >= 1 && n <= WORKSPACES_MAX && !afHas[n];
        if (fGood)
        {
            afHas[n] = TRUE;
            s_anPlaces[i] = (UINT)n;
        }
        psz = StrChrW(psz, L' ');
        psz = psz != NULL ? psz + 1 : L"";
    }
    if (fGood && psz[0] == L'\0' && s_anPlaces[1] == WORKSPACE_DEFAULT)
        return;
    for (i = 1; i <= WORKSPACES_MAX; i++)
        s_anPlaces[i] = i;
}

UINT Workspaces_GetOrder(UINT *panOrder)
{
    UINT i, c = 0;

    ReadPlaces();
    for (i = 2; i <= WORKSPACES_MAX; i++)
        if (IsThere(s_anPlaces[i]))
            panOrder[c++] = s_anPlaces[i];
    return c;
}

void Workspaces_SetOrder(const UINT *panOrder, UINT c)
{
    WCHAR szOrder[64] = L"1";
    BOOL afHas[WORKSPACES_MAX + 1];
    UINT i;

    ZeroMemory(afHas, sizeof(afHas));
    afHas[WORKSPACE_DEFAULT] = TRUE;
    for (i = 0; i < c; i++)
    {
        afHas[panOrder[i]] = TRUE;
        wnsprintfW(szOrder + lstrlenW(szOrder), 8, L" %u", panOrder[i]);
    }

    /* The free ones come after them. */
    for (i = 1; i <= WORKSPACES_MAX; i++)
        if (!afHas[i])
            wnsprintfW(szOrder + lstrlenW(szOrder), 8, L" %u", i);
    Settings_SetWorkspaceOrder(szOrder);
    ReadPlaces();
}

void Workspaces_ChooseOrder(HWND hwndOwner)
{
    WorkspaceDlg_Order(hwndOwner);
}

/* The menu is there only if the user wants workspaces. It is taken off the bar, and kept. */
static void ShowMenu(void)
{
    static HMENU s_hMenu;
    HMENU hBar = GetMenu(g_hwndFrame);
    int iHelp = -1;
    int i;

    for (i = GetMenuItemCount(hBar) - 1; i >= 0; i--)
    {
        HMENU hMenu = GetSubMenu(hBar, i);

        if (hMenu == NULL)
            continue;
        if (GetMenuState(hMenu, IDM_HELP_ABOUT, MF_BYCOMMAND) != (UINT)-1)
            iHelp = i;
        if (GetMenuState(hMenu, IDM_WORKSPACE_NEW, MF_BYCOMMAND) == (UINT)-1)
            continue;
        if (g_settings.fWorkspaces)
            return;
        s_hMenu = hMenu;
        RemoveMenu(hBar, (UINT)i, MF_BYPOSITION);
        DrawMenuBar(g_hwndFrame);
        return;
    }

    if (g_settings.fWorkspaces && s_hMenu != NULL && iHelp >= 0)
    {
        InsertMenuW(hBar, (UINT)iHelp, MF_BYPOSITION | MF_POPUP, (UINT_PTR)s_hMenu, Str_Load(IDS_WS_MENU));
        DrawMenuBar(g_hwndFrame);
    }
}

/* "PMShell", or "PMShell - Work". */
static void NameFrame(void)
{
    WCHAR szName[WORKSPACE_CCH];
    WCHAR szTitle[WORKSPACE_CCH + 32];

    Str_Copy(szTitle, ARRAYSIZE(szTitle), Str_Load(IDS_APPTITLE));
    if (s_nCurrent != WORKSPACE_DEFAULT)
    {
        Workspaces_GetName(s_nCurrent, szName, ARRAYSIZE(szName));
        Str_Cat(szTitle, ARRAYSIZE(szTitle), L" - ");
        Str_Cat(szTitle, ARRAYSIZE(szTitle), szName);
    }
    SetWindowTextW(g_hwndFrame, szTitle);
}

/* The one the user was in last; without workspaces the first one, which has every group. The others stay written down. */
static UINT GetWanted(void)
{
    UINT n = g_settings.fWorkspaces ? Settings_GetWorkspace() : WORKSPACE_DEFAULT;

    return IsThere(n) ? n : WORKSPACE_DEFAULT;
}

void Workspaces_Load(void)
{
    s_nCurrent = GetWanted();
    Settings_UseWorkspace(s_nCurrent);
    NameFrame();
    ShowMenu();
}

void Workspaces_OnSetting(void)
{
    UINT n = GetWanted();

    ShowMenu();
    if (n != s_nCurrent)
    {
        Workspace_Leave();
        s_nCurrent = n;
        Settings_UseWorkspace(n);
        NameFrame();
        Workspace_Enter();
    }
    Workspace_DescribeActive();
}

BOOL Workspaces_HasOthers(void)
{
    UINT n = WORKSPACE_DEFAULT + 1;

    while (n <= WORKSPACES_MAX && !IsThere(n))
        n++;
    return n <= WORKSPACES_MAX;
}

UINT Workspaces_Current(void)
{
    return s_nCurrent;
}

static BOOL IsInAll(const PMGROUP *pg)
{
    return pg->pszRel[0] == L'\0' || pg->fDesktop;
}

BOOL Workspaces_Shows(const PMGROUP *pg)
{
    return s_nCurrent == WORKSPACE_DEFAULT || IsInAll(pg) || Settings_IsInWorkspace(pg->pszRel);
}

void Workspaces_PutIn(const WCHAR *pszRel)
{
    if (s_nCurrent != WORKSPACE_DEFAULT && !Settings_IsInWorkspace(pszRel))
        Settings_SetGroupState(pszRel, GS_MINIMIZED);
}

void Workspaces_TakeOut(const WCHAR *pszRel)
{
    if (s_nCurrent != WORKSPACE_DEFAULT)
        Settings_LeaveWorkspace(pszRel);
}

/* Beside the Find box. It is read out once the user has heard where the keyboard is now. */
static void TellWhere(void)
{
    WCHAR szName[WORKSPACE_CCH];
    WCHAR szText[WORKSPACE_CCH + 64];

    Workspaces_GetName(s_nCurrent, szName, ARRAYSIZE(szName));
    wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_WS_NOW), szName);
    Search_TellLater(szText, TELL_MS);
}

void Workspaces_GetViewName(WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[WORKSPACE_CCH];

    if (!g_settings.fWorkspaces)
    {
        Str_Copy(pszOut, cchOut, Str_Load(IDS_WS_ONLYVIEW));
        return;
    }
    Workspaces_GetName(s_nCurrent, szName, ARRAYSIZE(szName));
    wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_WS_VIEW), szName);
}

static void Use(UINT n)
{
    s_nCurrent = n;
    Settings_SetWorkspace(n);
    Settings_UseWorkspace(n);
    NameFrame();
}

void Workspaces_Go(UINT nPlace)
{
    WCHAR szNumber[16];
    WCHAR szText[64];
    UINT n;

    if (!g_settings.fWorkspaces)
    {
        Search_Tell(Str_Load(IDS_WS_OFF));
        return;
    }
    ReadPlaces();
    n = nPlace >= 1 && nPlace <= WORKSPACES_MAX ? s_anPlaces[nPlace] : 0;
    if (!IsThere(n))
    {
        wnsprintfW(szNumber, ARRAYSIZE(szNumber), L"%u", nPlace);
        wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_WS_NONE), szNumber);
        Search_Tell(szText);
        return;
    }

    if (n != s_nCurrent)
    {
        Workspace_Leave();
        Use(n);
        Workspace_Enter();
    }
    TellWhere();
}

/* TRUE with a name that can be used. Another workspace may have it: then the user is told, and asked again. */
static BOOL AskName(HWND hwndOwner, UINT idsTitle, WCHAR *pszName, UINT nOwn)
{
    WCHAR szOther[WORKSPACE_CCH];
    UINT n;

    for (;;)
    {
        if (!Dlg_AskName(hwndOwner, idsTitle, IDS_WS_NAMELABEL, pszName, WORKSPACE_CCH))
            return FALSE;

        for (n = WORKSPACE_DEFAULT; n <= WORKSPACES_MAX; n++)
        {
            Workspaces_GetName(n, szOther, ARRAYSIZE(szOther));
            if (n != nOwn && szOther[0] != L'\0' && lstrcmpiW(szOther, pszName) == 0)
                break;
        }
        if (n > WORKSPACES_MAX)
            return TRUE;

        Msg_Show(hwndOwner, IDS_WS_EXISTS, pszName, NULL, MB_OK | MB_ICONWARNING);
    }
}

/* It begins with all the groups there are, as they stand now; the user then says which of them it keeps. */
void Workspaces_New(HWND hwndOwner)
{
    WCHAR szName[WORKSPACE_CCH] = L"";
    UINT nPlace = 2;
    UINT i, n;

    /* The first place that is free. */
    ReadPlaces();
    while (nPlace <= WORKSPACES_MAX && IsThere(s_anPlaces[nPlace]))
        nPlace++;
    n = nPlace <= WORKSPACES_MAX ? s_anPlaces[nPlace] : 0;
    if (n == 0)
    {
        Msg_Show(hwndOwner, IDS_WS_FULL, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (!AskName(hwndOwner, IDS_WS_NEWTITLE, szName, 0))
        return;

    Workspace_Leave();
    Settings_SetWorkspaceName(n, szName);
    Use(n);
    for (i = 0; i < Model_CountAll(); i++)
        Settings_SetGroupState(Model_GetAny(i)->pszRel, Model_GetAny(i)->nState);
    Settings_SaveWindows(g_model.ppGroups, g_model.cGroups);
    GroupOrder_Save();
    Workspace_Enter();

    Workspaces_ChooseGroups(hwndOwner);
    TellWhere();
}

/* The first one always has every group, and is always there. */
static void TellAllHere(HWND hwndOwner)
{
    WCHAR szName[WORKSPACE_CCH];

    Workspaces_GetName(WORKSPACE_DEFAULT, szName, ARRAYSIZE(szName));
    Msg_Show(hwndOwner, IDS_WS_ALLHERE, szName, NULL, MB_OK | MB_ICONINFORMATION);
}

void Workspaces_ChooseGroups(HWND hwndOwner)
{
    if (s_nCurrent == WORKSPACE_DEFAULT)
        TellAllHere(hwndOwner);
    else if (WorkspaceDlg_Show(hwndOwner))
        Workspace_Reload(NULL, FALSE);
}

void Workspaces_Rename(HWND hwndOwner)
{
    WCHAR szName[WORKSPACE_CCH];

    Workspaces_GetName(s_nCurrent, szName, ARRAYSIZE(szName));
    if (!AskName(hwndOwner, IDS_WS_RENAMETITLE, szName, s_nCurrent))
        return;
    Settings_SetWorkspaceName(s_nCurrent, szName);
    NameFrame();
    Workspace_DescribeAgain();
}

void Workspaces_Delete(HWND hwndOwner)
{
    WCHAR szName[WORKSPACE_CCH], szHome[WORKSPACE_CCH];
    UINT n = s_nCurrent;

    if (n == WORKSPACE_DEFAULT)
    {
        TellAllHere(hwndOwner);
        return;
    }

    Workspaces_GetName(n, szName, ARRAYSIZE(szName));
    Workspaces_GetName(WORKSPACE_DEFAULT, szHome, ARRAYSIZE(szHome));
    if (Msg_Show(hwndOwner, IDS_WS_DELETE, szName, szHome, MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK)
        return;

    Workspaces_Go(WORKSPACE_DEFAULT);
    Settings_SetWorkspaceName(n, NULL);
}

BOOL Workspaces_TakeOutGroup(HWND hwndOwner, const PMGROUP *pg, WCHAR *pszTold, UINT cchTold)
{
    WCHAR szRel[MAX_PATH], szNext[MAX_PATH];

    if (s_nCurrent == WORKSPACE_DEFAULT || pg == NULL || pg->fResults)
        return FALSE;

    pszTold[0] = L'\0';
    if (IsInAll(pg))
    {
        Msg_Show(hwndOwner, IDS_WS_INALL, pg->pszName, NULL, MB_OK | MB_ICONINFORMATION);
        return TRUE;
    }

    Str_Copy(szRel, ARRAYSIZE(szRel), pg->pszRel);
    GroupOrder_GetNeighbour(pg, szNext, ARRAYSIZE(szNext));
    Workspaces_TakeOut(szRel);
    wnsprintfW(pszTold, (int)cchTold, Str_Load(IDS_WS_TAKENOUT), pg->pszName);
    Workspace_Reload(pg == Workspace_GetActive() ? szNext : NULL, FALSE);
    return TRUE;
}

void Workspaces_FillMenu(HMENU hMenu)
{
    WCHAR szName[WORKSPACE_CCH];
    WCHAR szEntry[2 * WORKSPACE_CCH + 16];
    BOOL fNamed = s_nCurrent != WORKSPACE_DEFAULT;
    UINT c = 0;
    UINT i;

    ReadPlaces();
    for (i = 1; i <= WORKSPACES_MAX; i++)
    {
        UINT n = s_anPlaces[i];

        DeleteMenu(hMenu, IDM_WORKSPACE_FIRST + i - 1, MF_BYCOMMAND);
        if (!IsThere(n))
            continue;
        c++;

        Workspaces_GetName(n, szName, ARRAYSIZE(szName));
        Menu_FormatEntry(i, szName, szEntry, ARRAYSIZE(szEntry));
        wnsprintfW(szEntry + lstrlenW(szEntry), 16, L"\tCtrl+%u", i % 10);
        AppendMenuW(hMenu, MF_STRING | (n == s_nCurrent ? MF_CHECKED : MF_UNCHECKED), IDM_WORKSPACE_FIRST + i - 1, szEntry);
    }

    EnableMenuItem(hMenu, IDM_WORKSPACE_GROUPS, MF_BYCOMMAND | (fNamed ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_WORKSPACE_ORDER, MF_BYCOMMAND | (c > 1 ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_WORKSPACE_DELETE, MF_BYCOMMAND | (fNamed ? MF_ENABLED : MF_GRAYED));
}
