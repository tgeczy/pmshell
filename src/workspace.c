/*
 * WORKSPACE.C
 *   All the group windows together.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "workspace.h"
#include "apps.h"
#include "a11y.h"
#include "group.h"
#include "grouporder.h"
#include "search.h"
#include "settings.h"
#include "startmenu.h"
#include "util.h"

/* The group to make current: the named one, else the first open one. */
static PMGROUP *ChooseActive(const WCHAR *pszRel)
{
    PMGROUP *pg = pszRel ? Model_FindGroup(&g_model, pszRel) : NULL;
    UINT i;

    for (i = 0; pg == NULL && i < g_model.cGroups; i++)
    {
        if (g_model.ppGroups[i]->nState != GS_MINIMIZED)
            pg = g_model.ppGroups[i];
    }

    if (pg == NULL && g_model.cGroups > 0)
        pg = g_model.ppGroups[0];

    return pg;
}

/*
 * Makes a window for every group of the model, in the model's order,
 * which is also the order of the icons.
 */
static void CreateWindows(const WCHAR *pszActiveRel, BOOL fOpenActive)
{
    PMGROUP *pgActive;
    UINT i;

    SendMessageW(g_hwndMDI, WM_SETREDRAW, FALSE, 0);

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        GroupWnd_Create(pg, pg->nState == GS_MINIMIZED);
    }

    pgActive = ChooseActive(pszActiveRel);
    if (pgActive != NULL && pgActive->hwnd != NULL)
    {
        SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pgActive->hwnd, 0);

        if (fOpenActive && IsIconic(pgActive->hwnd))
            SendMessageW(g_hwndMDI, WM_MDIRESTORE, (WPARAM)pgActive->hwnd, 0);

        /* Only one MDI child can be maximized, and it is the current one. */
        if (pgActive->nState == GS_MAXIMIZED)
            SendMessageW(g_hwndMDI, WM_MDIMAXIMIZE, (WPARAM)pgActive->hwnd, 0);
    }

    SendMessageW(g_hwndMDI, WM_SETREDRAW, TRUE, 0);
    SendMessageW(g_hwndMDI, WM_MDIICONARRANGE, 0, 0);
    RedrawWindow(g_hwndMDI, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void ReadGroups(void)
{
    StartMenu_Scan(&g_model);
    Apps_AddGroup(&g_model);
}

void Workspace_Load(void)
{
    UINT i;

    ReadGroups();

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        pg->nState = Settings_GetGroupState(pg->pszRel);
        pg->cVisits = Settings_GetVisits(pg->pszRel);
    }

    CreateWindows(NULL, FALSE);
}

void Workspace_Reload(const WCHAR *pszActiveRel, BOOL fOpen)
{
    PMMODEL old;
    PMGROUP *pgActive;
    WCHAR szActiveRel[MAX_PATH];
    WCHAR szChosen[MAX_PATH] = L"";
    int iItem;
    /* From within a dialog the keyboard stays in the dialog. */
    BOOL fHadFocus = (GetFocus() != NULL && IsWindowEnabled(g_hwndFrame));
    BOOL fSameGroup;
    UINT i;

    /* Search results point into the groups that are about to be replaced. */
    Search_Cancel();

    old = g_model;
    pgActive = Workspace_GetActive();

    /* The group that is current now stays current, unless one is named. */
    szActiveRel[0] = L'\0';
    if (pszActiveRel != NULL)
        Str_Copy(szActiveRel, ARRAYSIZE(szActiveRel), pszActiveRel);
    else if (pgActive != NULL)
        Str_Copy(szActiveRel, ARRAYSIZE(szActiveRel), pgActive->pszRel);
    fSameGroup = pgActive != NULL && lstrcmpiW(szActiveRel, pgActive->pszRel) == 0;

    /* And so does its item, wherever in the list it comes now. */
    iItem = pgActive != NULL ? GroupWnd_GetSelection(pgActive) : -1;
    if (iItem >= 0 && (UINT)iItem < pgActive->cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), pgActive->pItems[iItem].pszPath);

    /* Keep the keyboard out of the windows that are about to go. */
    if (fHadFocus)
        SetFocus(g_hwndFrame);

    SendMessageW(g_hwndMDI, WM_SETREDRAW, FALSE, 0);
    for (i = 0; i < old.cGroups; i++)
    {
        PMGROUP *pg = old.ppGroups[i];

        pg->nState = GroupWnd_GetState(pg);
        if (pg->hwnd != NULL)
            SendMessageW(g_hwndMDI, WM_MDIDESTROY, (WPARAM)pg->hwnd, 0);
    }

    /* No group is current now; nothing of the old ones may be remembered. */
    Workspace_DescribeActive();

    g_model.ppGroups = NULL;
    g_model.cGroups = 0;
    g_model.cGroupsAlloc = 0;
    ReadGroups();

    /* A group that was here before comes back as it stood. */
    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];
        const PMGROUP *pgOld = Model_FindGroup(&old, pg->pszRel);

        pg->nState = pgOld ? pgOld->nState : Settings_GetGroupState(pg->pszRel);
        pg->cVisits = pgOld ? pgOld->cVisits : Settings_GetVisits(pg->pszRel);
        pg->fPassing = pgOld != NULL && pgOld->fPassing;
    }

    Model_Free(&old);
    CreateWindows((pszActiveRel != NULL || pgActive != NULL) ? szActiveRel : NULL, fOpen);

    pgActive = Workspace_GetActive();
    if (pgActive != NULL && Model_FindItemByPath(pgActive, szChosen) >= 0)
        iItem = Model_FindItemByPath(pgActive, szChosen);
    else if (!fSameGroup)
        iItem = -1;

    /* Gone from the disk, or in a folder with a new name: then the same place in the list. */
    if (pgActive != NULL && iItem >= 0 && pgActive->cItems > 0)
        GroupWnd_Select(pgActive, min(iItem, (int)pgActive->cItems - 1));

    if (fHadFocus)
        Workspace_FocusActive();
}

void Workspace_SaveStates(void)
{
    UINT i;

    Settings_ClearGroupStates();

    for (i = 0; i < g_model.cGroups; i++)
    {
        const PMGROUP *pg = g_model.ppGroups[i];

        Settings_SetGroupState(pg->pszRel, pg->fPassing ? GS_MINIMIZED : GroupWnd_GetState(pg));
    }
}

PMGROUP *Workspace_GetActive(void)
{
    HWND hwnd = (HWND)SendMessageW(g_hwndMDI, WM_MDIGETACTIVE, 0, 0);

    return hwnd ? (PMGROUP *)GetWindowLongPtrW(hwnd, GWLP_USERDATA) : NULL;
}

void Workspace_OpenGroup(PMGROUP *pg, int iItem)
{
    PMGROUP *pgFrom = Workspace_GetActive();

    if (pg->hwnd == NULL)
        return;

    /* Opened before it is current, or a screen reader hears of a minimized group on the way. */
    if (IsIconic(pg->hwnd))
        ShowWindow(pg->hwnd, SW_SHOWNOACTIVATE);
    SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
    pg->fPassing = FALSE;

    if (iItem >= 0)
        GroupWnd_Select(pg, iItem);

    GroupWnd_TakeFocus(pg);

    if (pgFrom != NULL && pgFrom != pg && pgFrom->fPassing)
        ShowWindow(pgFrom->hwnd, SW_SHOWMINNOACTIVE);
}

/* The search results are a window beside the groups, but not in the model. */
static PMGROUP *FindResults(void)
{
    HWND hwnd;

    for (hwnd = GetWindow(g_hwndMDI, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        PMGROUP *pg = GroupWnd_FromWindow(hwnd);

        if (pg != NULL && pg->fResults)
            return pg;
    }

    return NULL;
}

void Workspace_Step(BOOL fBack)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgFrom = Workspace_GetActive();
    PMGROUP *pgResults = FindResults();
    PMGROUP *pgTo;
    UINT cGroups = g_model.cGroups;
    UINT i;
    BOOL fWasIcon;

    if (ppGroups == NULL)
        return;

    /* GroupOrder_Make leaves room for one more. */
    if (pgResults != NULL)
        ppGroups[cGroups++] = pgResults;

    for (i = 0; i < cGroups && ppGroups[i] != pgFrom; i++)
        ;

    if (cGroups > 0)
    {
        pgTo = ppGroups[(i + (fBack ? cGroups - 1 : 1)) % cGroups];
        fWasIcon = pgTo->hwnd != NULL && IsIconic(pgTo->hwnd);
        Workspace_OpenGroup(pgTo, -1);
        pgTo->fPassing = fWasIcon;
    }

    Mem_Free(ppGroups);
}

void Workspace_VisitGroup(PMGROUP *pg)
{
    GroupOrder_CountVisit(pg);
    Workspace_OpenGroup(pg, -1);
}

void Workspace_FocusActive(void)
{
    PMGROUP *pg = Workspace_GetActive();

    if (pg != NULL)
        GroupWnd_TakeFocus(pg);
    else
        SetFocus(g_hwndMDI);
}

void Workspace_DescribeActive(void)
{
    static const PMGROUP *s_pgDescribed;
    const PMGROUP *pg = Workspace_GetActive();
    WCHAR szName[MAX_PATH + 64];

    if (pg != NULL && (pg->hwnd == NULL || !IsIconic(pg->hwnd)))
        pg = NULL;

    /* Said once for each group the user lands on, not on every resize. */
    if (pg == s_pgDescribed)
        return;
    s_pgDescribed = pg;

    if (pg == NULL)
    {
        A11y_ClearName(g_hwndMDI);
        return;
    }

    wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_ICONNAME), pg->pszName);
    A11y_SetName(g_hwndMDI, szName);
    A11y_NameChanged(g_hwndMDI);
}

/* ---- Moving between groups from a minimized one ---- */

/* An open group is not on the way: the keyboard would end up among its items. */
static BOOL IsIcon(UINT iGroup)
{
    HWND hwnd = g_model.ppGroups[iGroup]->hwnd;

    return hwnd != NULL && IsIconic(hwnd);
}

/* The first minimized group from iGroup on, in steps of nStep; with none left, the user stays. */
static void GoToIcon(int iGroup, int nStep)
{
    while (iGroup >= 0 && iGroup < (int)g_model.cGroups && !IsIcon((UINT)iGroup))
        iGroup += nStep;

    if (iGroup >= 0 && iGroup < (int)g_model.cGroups)
        SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)g_model.ppGroups[iGroup]->hwnd, 0);
}

/* The next minimized group after iFrom, going round, whose name begins with the letter. */
static BOOL GoToGroupByLetter(int iFrom, WCHAR chLetter)
{
    WCHAR szLetter[2];
    UINT iStep;

    szLetter[0] = chLetter;
    szLetter[1] = L'\0';

    for (iStep = 1; iStep <= g_model.cGroups; iStep++)
    {
        UINT iGroup = (UINT)(iFrom + (int)iStep) % g_model.cGroups;

        if (IsIcon(iGroup) && StrCmpNIW(g_model.ppGroups[iGroup]->pszName, szLetter, 1) == 0)
        {
            GoToIcon((int)iGroup, 1);
            return TRUE;
        }
    }

    return FALSE;
}

BOOL Workspace_PreTranslate(const MSG *pmsg)
{
    int iGroup;

    if (pmsg->hwnd != g_hwndMDI || g_model.cGroups == 0)
        return FALSE;

    if (pmsg->message != WM_KEYDOWN && pmsg->message != WM_CHAR)
        return FALSE;

    /* The search results are not one of the groups: from there, start at the first. */
    iGroup = Model_IndexOfGroup(&g_model, Workspace_GetActive());

    if (pmsg->message == WM_CHAR)
        return pmsg->wParam > L' ' && GoToGroupByLetter(iGroup, (WCHAR)pmsg->wParam);

    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
        return FALSE;

    switch (pmsg->wParam)
    {
    case VK_RIGHT:
    case VK_DOWN:
        GoToIcon(iGroup + 1, 1);
        return TRUE;

    case VK_LEFT:
    case VK_UP:
        GoToIcon(iGroup - 1, -1);
        return TRUE;

    case VK_HOME:
        GoToIcon(0, 1);
        return TRUE;

    case VK_END:
        GoToIcon((int)g_model.cGroups - 1, -1);
        return TRUE;
    }

    return FALSE;
}
